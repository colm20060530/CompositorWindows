"""Package a standalone Windows executable with offline third-party notices."""
import ctypes as c
import os
from pathlib import Path
from shutil import copyfile
import sys

root = Path(__file__).resolve().parent
source = root / "dist" / sys.argv[1] if len(sys.argv) > 1 else root / "dist"
target = root / "releases" / "CompositorWindows.exe"
target.parent.mkdir(exist_ok=True)
tmp = target.with_suffix(".staging.exe")
files = [source / "LICENSE", *sorted(source.glob("*-LICENSE.txt")),
         source / "RAW-LICENSES.md", source / "RTMDet-NOTICE.md",
         root / "vendor/subject/ONNXRuntime-ThirdPartyNotices.txt",
         root / "vendor/subject/U2Net-LICENSE.txt", root / "src/assets/README.md"]
data = b"\n\n".join(b"=== " + f.name.encode() + b" ===\n" + f.read_bytes() for f in files)
dll = c.WinDLL("kernel32", use_last_error=True)
ptr = c.c_void_p
begin = dll.BeginUpdateResourceW
begin.argtypes, begin.restype = [c.c_wchar_p, c.c_int], ptr
update = dll.UpdateResourceW
update.argtypes = [ptr, ptr, c.c_wchar_p, c.c_ushort, ptr, c.c_uint]
end = dll.EndUpdateResourceW
end.argtypes = [ptr, c.c_int]
try:
    copyfile(source / "CompositorWindows.exe", tmp)
    handle = begin(str(tmp), 0)
    if not handle:
        raise c.WinError(c.get_last_error())
    if not update(handle, 10, "LICENSES", 0, data, len(data)):
        error = c.get_last_error()
        end(handle, 1)
        raise c.WinError(error)
    if not end(handle, 0):
        raise c.WinError(c.get_last_error())
    if data not in tmp.read_bytes():
        raise RuntimeError("Missing license resource")
    os.replace(tmp, target)
finally:
    tmp.unlink(missing_ok=True)
print(target)
