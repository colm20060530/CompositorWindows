# Temperature conversion reference

Adobe DNG SDK 1.4 source, pinned Android mirror revision `ffee7a6`:
https://android.googlesource.com/platform/external/dng_sdk/+/ffee7a6/source/dng_temperature.cpp

`dng_temperature.cpp` and `LICENSE` are unmodified reference copies.
`temperature_table.h` extracts its Robertson isotemperature table.
`src/raw_white_balance.h` adapts its CIE 1960 uv temperature/tint conversion
without SDK dependencies, adds input validation and rejects unsupported inverses.
The camera matrix conversion, capability checks and integration are Windows code.

This product includes DNG technology under license by Adobe Systems Incorporated.
Retain the accompanying copyright notices and license with any distribution.
This does not establish equivalence to Apple's CIRAWFilter or camera-reported CCT.
