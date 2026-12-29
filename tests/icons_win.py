"""Check embedded icons and the independent WiX icon through Windows itself."""
from ctypes import WinDLL, c_int, c_void_p, c_wchar_p, cast, get_last_error, WinError
from ctypes import wintypes as w
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"scripts"))
from windows import ICON_SIZES, icon_file


def verify_msi(path):
    """Read the actual Icon stream. A valid app icon can still duplicate a whole EXE."""
    import ctypes as c

    msi = WinDLL("msi")
    handle = w.UINT
    db, view, row = handle(), handle(), handle()
    def call(name, types, *args):
        method = getattr(msi,name)
        method.argtypes = types
        method.restype = w.UINT
        rc = method(*args)
        if rc:
            raise OSError(rc, f"{name} failed")

    try:
        out = c.POINTER(handle)
        call("MsiOpenDatabaseW", (w.LPCWSTR,w.LPCWSTR,out), str(path.resolve()),None,c.byref(db))
        sql = "SELECT `Data` FROM `Icon` WHERE `Name` = 'Harepath.ico'"
        call("MsiDatabaseOpenViewW", (handle,w.LPCWSTR,out), db,sql,c.byref(view))
        call("MsiViewExecute", (handle,handle), view,0)
        call("MsiViewFetch", (handle,out), view,c.byref(row))
        expected = icon_file()
        size = w.DWORD(len(expected)+1)
        buf = c.create_string_buffer(size.value)
        call("MsiRecordReadStream", (handle,w.UINT,c_void_p,c.POINTER(w.DWORD)),
             row,1,buf,c.byref(size))
        if buf.raw[:size.value]!=expected:
            raise ValueError("The MSI must contain the standalone Harepath.ico file")
        print(f"Verified the {size.value:,}-byte icon inside the compiled installer")
    finally:
        for obj in row, view, db:
            if obj.value:
                msi.MsiCloseHandle(obj)


def verify(exe):
    kernel = WinDLL("kernel32",use_last_error=True)
    gfx = WinDLL("user32",use_last_error=True)
    kernel.LoadLibraryExW.argtypes = w.LPCWSTR,w.HANDLE,w.DWORD
    kernel.LoadLibraryExW.restype = w.HMODULE
    kernel.FreeLibrary.argtypes = (w.HMODULE,)
    gfx.LoadImageW.argtypes = w.HANDLE,c_void_p,w.UINT,c_int,c_int,w.UINT
    gfx.LoadImageW.restype = w.HANDLE
    gfx.DestroyIcon.argtypes = (w.HANDLE,)
    module = kernel.LoadLibraryExW(str(exe.resolve()),None,0x02|0x20)
    if not module:
        raise WinError(get_last_error())
    try:
        with tempfile.TemporaryDirectory() as work:
            path=Path(work)/"Harepath.ico"
            path.write_bytes(icon_file())
            ico=c_wchar_p(str(path))
            for size in ICON_SIZES:
                for h,identifier,flags in [(module,101,0),(None,cast(ico,c_void_p),0x10)]:
                    icon=gfx.LoadImageW(h,identifier,1,size,size,flags)
                    if not icon:
                        raise WinError(get_last_error())
                    assert gfx.DestroyIcon(icon)
            print(f"Windows loaded the app and installer icons at {len(ICON_SIZES)} sizes")
    finally:
        kernel.FreeLibrary(module)


if __name__=="__main__":
    verify(Path(sys.argv[1]))
    if len(sys.argv)>2:
        verify_msi(Path(sys.argv[2]))
