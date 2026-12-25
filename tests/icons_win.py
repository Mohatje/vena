"""Check embedded icons and the independent WiX icon through Windows itself."""
from ctypes import WinDLL, c_int, c_void_p, c_wchar_p, cast, get_last_error, WinError
from ctypes import wintypes as w
from pathlib import Path
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"scripts"))
from windows import ICON_SIZES, icon_file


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
            path=Path(work)/"Vena.ico"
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
