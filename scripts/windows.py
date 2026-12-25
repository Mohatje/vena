"""Turn the Blood release binary into a windowed Windows application.

The compiler supplies the entry point, long path and PerMonitorV2 manifest.
Update resources on a private copy and never change the input executable.
"""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import zlib

VERSION = tuple(map(int, (Path(__file__).resolve().parents[1]/"VERSION").read_text().strip().split("."))) + (0,)
APP = "Vena"
ICON_SIZES = (16,20,24,32,40,48,64,96,128,256)
pack = struct.pack


def version_info():
    def utf(s):
        return (s + "\0").encode("utf-16le")

    def pad(b):
        return b + bytes(-len(b) % 4)

    def chunk(key, value=b"", *children, text=False):
        data = pad(bytes(6) + utf(key)) + value
        for child in children:
            data = pad(data) + child
        units = len(value) // (2 if text else 1)
        return pack("<HHH", len(data), units, int(text)) + data[6:]

    a, b, d, e = VERSION
    version = (a << 16 | b, d << 16 | e)
    fixed = pack("<13I", 0xFEEF04BD, 0x10000, *version, *version, 63, 0, 0x40004, 1, 0, 0, 0)
    version_str = ".".join(map(str, VERSION[:3]))
    attrs = dict(FileDescription="Vena file explorer", FileVersion=version_str,
                 InternalName=APP, OriginalFilename=APP+".exe",
                 ProductName=APP, ProductVersion=version_str)
    values = [chunk(key, utf(value), text=True) for key, value in attrs.items()]
    strings = chunk("StringFileInfo", b"", chunk("040904B0", b"", *values, text=True), text=True)
    trans = chunk("VarFileInfo", b"", chunk("Translation", pack("<HH", 1033, 1200)), text=True)
    return chunk("VS_VERSION_INFO", fixed, strings, trans)


def icon(size):
    # Use small DIBs for shell views and lossless PNG for large sizes.
    samples = 4 if size <= 48 else 2
    unit = 24 / (size * samples)
    pixels = bytearray()
    png = size >= 64
    for row in (range(size) if png else reversed(range(size))):
        if png:
            pixels.append(0)  # PNG filter type for this scanline
        for col in range(size):
            base = red = 0
            for j in range(samples):
                y = (row*samples + j + 0.5)*unit
                for i in range(samples):
                    x = (col*samples + i + 0.5)*unit
                    dx, dy = max(0, abs(x-12)-7), max(0, abs(y-12)-7)
                    if dx*dx + dy*dy > 22.56:
                        continue
                    base += 1
                    h = y-5.0
                    if 0 <= h < 15:
                        inset = h*0.47
                        if 3.35+inset <= x <= 8.15+min(h,10.3)*0.45 and x < 12:
                            red += 1
                        elif 3.35+inset <= 24-x <= 8.15+min(h,10.3)*0.45 and x >= 12:
                            red += 1
            if base:
                channels = [(bg*(base-red)+fg*red)//base for bg,fg in [(24,92),(22,100),(22,255)]]
                if png:
                    channels.reverse()  # DIB uses BGRA, PNG uses RGBA
                pixels.extend((*channels, round(255*base/(samples*samples))))
            else:
                pixels.extend(bytes(4))
    if png:
        def block(tag, data):
            return pack(">I",len(data)) + tag + data + pack(">I",zlib.crc32(tag+data))
        header = pack(">IIBBBBB",size,size,8,6,0,0,0)
        return (b"\x89PNG\r\n\x1a\n" + block(b"IHDR",header)
                + block(b"IDAT",zlib.compress(pixels,9)) + block(b"IEND",b""))
    mask = bytes((size+31)//32 * 4 * size)
    return pack("<IiiHHIIiiII", 40,size,2*size,1,32,0,len(pixels),0,0,0,0) + pixels + mask


def icon_file():
    # Keep a standalone icon for the MSI. Referencing Vena.exe as the icon
    # would make Windows Installer include an entire second copy of the app.
    table = pack("<3H",0,1,len(ICON_SIZES))
    data = bytearray()
    for size in ICON_SIZES:
        offset = 6 + 16*len(ICON_SIZES) + len(data)
        blob = icon(size)
        table += pack("<BBBBHHII",size%256,size%256,0,0,1,32,len(blob),offset)
        data.extend(blob)
    return table + data


def resources(path):
    dll = c.WinDLL("kernel32", use_last_error=True)
    begin, put, end = dll.BeginUpdateResourceW, dll.UpdateResourceW, dll.EndUpdateResourceW
    begin.argtypes, begin.restype = (w.LPCWSTR,w.BOOL), w.HANDLE
    put.argtypes, put.restype = (w.HANDLE,c.c_void_p,c.c_void_p,w.WORD,c.c_void_p,w.DWORD), w.BOOL
    end.argtypes, end.restype = (w.HANDLE,w.BOOL), w.BOOL
    handle = begin(str(path), False)
    if not handle:
        raise c.WinError(c.get_last_error())

    def update(kind, number, blob):
        if not put(handle,kind,number,1033,blob,len(blob)):
            raise c.WinError(c.get_last_error())

    try:
        directory = pack("<3H",0,1,len(ICON_SIZES))
        for number, size in enumerate(ICON_SIZES,1):
            blob = icon(size)
            update(3,number,blob)
            directory += pack("<BBBBHHIH",size%256,size%256,0,0,1,32,len(blob),number)
        update(14,101,directory)
        update(16,1,version_info())
    except BaseException:
        end(handle,True)
        raise
    if not end(handle,False):
        raise c.WinError(c.get_last_error())


def windowed(path):
    data = bytearray(path.read_bytes())
    pe, = struct.unpack_from("<I",data,60)
    header = pe+24
    if data[pe:pe+4] != b"PE\0\0" or struct.unpack_from("<H",data,header)[0] != 0x20b:
        raise ValueError("Expected a PE32+ application")
    if b"PerMonitorV2" not in data or b"longPathAware" not in data:
        raise ValueError("Missing Blood desktop manifest")
    if struct.unpack_from("<II",data,header+112+4*8) != (0,0):
        raise ValueError("Refusing to modify a signed executable")
    struct.pack_into("<H",data,header+68,2)  # IMAGE_SUBSYSTEM_WINDOWS_GUI
    path.write_bytes(data)
    dll = c.WinDLL("imagehlp")
    checksum = dll.MapFileAndCheckSumW
    checksum.argtypes = (w.LPCWSTR,c.POINTER(w.DWORD),c.POINTER(w.DWORD))
    old, new = w.DWORD(), w.DWORD()
    if checksum(str(path),c.byref(old),c.byref(new)) != 0:
        raise RuntimeError("Unable to checksum PE")
    struct.pack_into("<I",data,header+64,new.value)
    path.write_bytes(data)


def build(src, dest):
    if src.resolve()==dest.resolve():
        raise ValueError("Supply separate input and output paths")
    dest.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        exe = Path(tmp)/"Vena.exe"
        shutil.copyfile(src,exe)
        resources(exe)
        windowed(exe)
        exe.replace(dest)
    print(f"{dest} ({dest.stat().st_size:,} bytes)")


if __name__=="__main__":
    build(Path(sys.argv[1]),Path(sys.argv[2]))
