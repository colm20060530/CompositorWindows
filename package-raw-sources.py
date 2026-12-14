"""Build the offline source/license payload accompanying the embedded RAW code."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent
destination = root / 'build' / 'raw-source.zip'
destination.parent.mkdir(exist_ok=True)
files = []
for folder in ('vendor/libraw', 'vendor/dng-temperature'):
    for path in (root / folder).rglob('*'):
        if not path.is_file() or any(p in ('.git', 'object', 'bin', 'lib') for p in path.relative_to(root / folder).parts):
            continue
        if path.suffix.lower() in ('.exe', '.dll', '.obj', '.lib', '.pdb', '.ilk', '.idb'):
            continue
        files.append(path)
files += list((root / 'src').glob('raw_*'))
files += [root / p for p in ('build-raw.ps1', 'tests/raw_decode_probe.cpp', 'tests/make_raw_fixture.py', 'src/latest_preview.h', 'vendor/DitherPixels.cpp', 'vendor/DitherPixels.h', 'vendor/Compositor-LICENSE.txt', 'docs/RAW-LICENSES.md')]
with ZipFile(destination, 'w', ZIP_DEFLATED, compresslevel=9) as archive:
    for folder in ('object', 'lib', 'bin'):
        archive.writestr(f'vendor/libraw/{folder}/', b'')
    for path in sorted(set(files)):
        archive.write(path, path.relative_to(root).as_posix())
print(f'RAW source/license payload: {len(files)} files, {destination.stat().st_size} bytes')
