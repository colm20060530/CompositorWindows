# RAW component source and notices

LibRaw 0.21-stable, commit e082a6e54497959d758c9fa94c12b0c3bad3c3aa,
is distributed under the CDDL 1.0 option offered in its COPYRIGHT file.
The unmodified LibRaw source, complete notices and both upstream license texts
are included in raw-source.zip. No optional GPL demosaic packs, RawSpeed,
DNG SDK decoder, JPEG or LCMS libraries are enabled in this build.
The library is linked statically as part of a larger work under CDDL section 3.6;
its corresponding source and license remain available under the CDDL option.
This is the selected distribution route, replacing the earlier exploratory
plan to use LGPL dynamic linking. No LibRaw source file was modified.

This product includes DNG technology under license by Adobe Systems Incorporated.
The Adobe temperature conversion source, adapted table and applicable license
are in vendor/dng-temperature within the same archive. Their notices are retained.
The Windows temperature adaptation is src/raw_white_balance.h.
Compositor-derived dither code retains its original MIT attribution.

Every release EXE embeds raw-source.zip as resource 209. The RAW window extracts
an identical copy beside the program in CompositorWindows-data/raw/raw-source.zip
on first RAW use. The portable archive also includes raw-source.zip directly.
Thus the sources and licenses are available offline even when only the EXE is
copied. The About dialog identifies this location. If that directory is not
writable, use the portable package source archive or move the EXE to a writable
folder. No download is required.

To reproduce the decoder probe, extract the source archive and run
`powershell -ExecutionPolicy Bypass -File build-raw.ps1` with MSVC x64 and Python.
The source archive includes original synthetic-fixture generation and the tests.
