# RAW backend development history

Current handoff (2026-10-31): the RAW backend is now integrated into the
0.107.0 application, native develop panel, Open/import/drop flows and offline
source package. See RAW-RELEASE-0.107.0.zh-CN.md for delivery validation and
limitations. Entries below preserve the chronological development record;
references to missing UI or development-only static linkage are historical.

Source: LibRaw 0.21-stable, commit e082a6e54497959d758c9fa94c12b0c3bad3c3aa.
Original source and both license texts are retained under vendor/libraw.
The current static link is a development probe only, not a distributed product.
Distribution license and source obligations must be resolved before embedding it.

Implemented src/raw_decode.cpp: full RAW unpack and demosaic, camera white balance,
linear sRGB 16-bit output, orientation through LibRaw processing, dimensions and
pixel buffer validation, memory ceiling for LibRaw unpack and cancellation callback.
The 512 MiB setting bounds LibRaw raw unpack allocation, not the whole process.
No UI or file-dialog changes are made. This is not the RAW develop feature yet.

2026-10-30: MSVC 2019 compiled the decoder. Kodak DC50 sample from rawpy/test
produced 768x512 nonconstant RGB16 pixels; pre-canceled request was rejected.
This validates one format, not color accuracy or complete cancellation coverage.

Reproduce with: .\build-raw.ps1 -Sample <your-RAW-file>
Probe source is tests/raw_decode_probe.cpp. The CC BY-NC-SA sample used for testing
was removed after verification and is not included in the distribution.

Remaining: camera white balance / temperature model, exposure and tone rendering,
preview concurrency and measurements, full-size confirmation, source file safety,
import batch integration, examples, packaging, licenses, and full regression.
Existing product build.ps1 -Test regression: TOTAL 5292 checks passed. New RAW backend is tested by its separate probe; it is not linked into the released application.

2026-10-30 output-stage implementation:
- src/raw_output.h converts existing linear sRGB RGB16 to sRGB BGRA8 with exposure -3..3 EV.
- Uses the existing upstream-derived dither_quantize16; noise is deterministic and can shift quantization by one code value, including at clipped white.
- Strict source dimensions/buffer validation, finite exposure validation, and cancellation checks around stages and scanlines.
- test-raw-output.ps1: 15 focused checks passed, including channel order, alpha, sRGB midtone, exposure, deterministic output, source immutability, invalid inputs and pre-cancellation.
- This pipeline starts after as-shot white balance and does not preserve unclipped sensor highlight headroom. It is not yet an adequate substitute for adjustable RAW development. Temperature/tint and sensor-stage exposure must be designed before exposing UI controls.
- No application integration, preview benchmark or new release in this step. Existing 5292-test product result is from the preceding step, not rerun here.

2026-10-31 reusable decode session:
- RawDecodeSession unpacks the file once; repeated render calls follow LibRaw samples/multirender_test.cpp's documented reuse path.
- Explicit camera-space RGBG gains are validated and set before dcraw_process; returning to as-shot clears all manual gains and disables auto white balance.
- Progress callback pointers are cleared after each operation. Processing failure/cancellation invalidates the session so a caller must reopen rather than reuse uncertain internal state. Pre-cancellation and invalid settings leave a healthy session usable.
- Kodak fixture probe passed: repeated default equals one-shot; manual gains change pixels; reset gives byte-identical defaults; invalid gain and pre-cancel reject without damaging subsequent results.
- This is not yet a Kelvin/tint model. LibRaw exp_bef clamps gain to 0.25..8 (-2..3 EV), whereas original RAW UI exposes -3..3 EV. Do not silently clamp the original UI or advertise sensor-stage highlight recovery. Exposure integration remains unresolved.
- Product binary is unchanged. No UI tests or end-to-end RAW import were performed in this step. Temporary licensed sample removed.

2026-10-31 bounded preview processing:
- render accepts previewLimit=0 for full resolution or 32..2048 for preview. Above the limit LibRaw half_size is enabled, then area averaging in linear light bounds the longest edge. Aspect ratio is rounded to integer output pixels.
- Each render explicitly resets half_size. Confirmation does not upscale or reuse preview pixels: it processes the unpacked original again.
- Source correspondence: RawImporter.Queue's separate limited/full rendering, Windows replacement uses LibRaw half_size and area sampling rather than CIRAWFilter draft scaling.
- Real Kodak DC50 probe passed 128/32 preview dimensions, aspect ratio, deterministic repeated preview, manual WB preview, exact full-size WB restoration, independence from caller-modified preview pixels, invalid-limit rejection, and byte-identical full-size results after preview switching.
- The final multi-render test segment took 179 ms on this 768x512 sample; this is multiple sequential operations, NOT input-to-visible latency or a large-RAW performance claim. Existing output-stage 15 checks also passed.
- UI, worker scheduling/coalescing, temperature/tint conversion, source-stage exposure and distribution remain unfinished. No release binary changed. Licensed test fixture removed after validation.

2026-10-31 exposure normalization implementation:
- Added exposure -3..3 EV to RawDecodeSession::render. A LibRaw pre_scalecolors callback changes the black-subtracted normalization denominator by 2^(-EV), before camera-channel scaling/clipping. This avoids exp_bef's -2 EV lower bound and avoids applying exposure after final RGB clipping. Nonfinite/out-of-range input and denominator overflow are rejected.
- exposure=0 leaves the original denominator untouched; rawOutputBGRA must receive exposure=0 when upstream exposure was used, to avoid applying it twice.
- Kodak sample: -3 EV lowers aggregate linear output; +1 EV increases it; restoring zero reproduces the original RGB16 bytes. Existing preview/full, WB and cancellation checks also pass. The complete multi-render test segment took 272 ms, not a frame-latency measurement.
- This custom LibRaw integration is a Windows replacement, not proof of CIRAWFilter equivalence or recovery of sensor-clipped highlights. Additional Bayer/X-Trans and real-camera validation remains required.
- No RAW UI, full import integration, licensing/distribution completion or release has been produced yet.

2026-10-31 asynchronous preview worker:
- latest_preview.h supplies one worker, one replaceable pending input and one generation-tagged result. Superseded output/errors are not published. A running render finishes normally so successful LibRaw sessions remain reusable; pending requests coalesce. stop signals cooperative cancellation and joins before releasing captured state.
- raw_preview.h binds the scheduler to one worker-owned RawDecodeSession; errors discard uncertain decoder state before retry. Window access is deliberately absent from the worker.
- latest_preview_tests.cpp validates 100 input requests while first render is blocked: only inputs 1 and 100 are processed, followed by explicit error/retry cases. Active cancellation and stopped-worker rejection pass.
- Actual Kodak decode probe submits 25 asynchronous exposure settings and confirms generation 25 exactly matches synchronous latest-value RGB16 output. Existing output 15 checks passed. This is not GUI latency evidence; large-frame stale-work completion cost remains to measure.
- RAW UI, Kelvin/tint/boost model, import entry points, packaging and end-to-end tests are still not implemented. No released executable changed.

2026-10-31 temperature/tint and exposure validation:
- raw_white_balance.h adapts the Adobe DNG SDK Robertson temperature/tint model;
  original source, table and license retained in vendor/dng-temperature.
  Camera conversion uses the effective LibRaw rgb_cam and initial pre_mul,
  captured before processing mutates normalization. Three-color RGB only;
  missing/invalid calibration and pre-balanced/special sensors are gated.
- RawDecodeSession exposes capability/as-shot estimates and renderTemperatureTint.
  RawLinearImage carries calibration metadata to the UI-side consumer, and
  RawPreviewRequest accepts an optional temperatureTint. Empty settings retain
  exact as-shot reset; conflicting manual modes reject rather than guessing.
- 2000..12000 K / -150..150 tint inputs are validated. Some extreme combinations
  are nonphysical or outside a camera matrix; they reject explicitly, not clamp.
  Out-of-range as-shot estimates stay unmodified. No CIRAWFilter equivalence,
  dual-illuminant profile interpolation or photographic color-accuracy claim.
- Added 114 mathematical WB checks; original 15 output checks and worker tests
  pass. build-raw.ps1 now generates/cleans an original synthetic Bayer DNG when
  no Sample is supplied. It tests exposure ratios, pre-output-clipping headroom,
  bounds, exact reset and source-file SHA256 preservation.
- The 21 MP Canon 5D Mark II probe passes manual Kelvin/tint, preview/full
  switching, exact reset, invalid settings, pre-cancel and async error/retry.
  Kodak DC50 passes existing decode/exposure/manual-gain/reset checks, but final
  strict calibration checks disable Kelvin support for this legacy sample;
  it is not counted as a successful Kelvin conversion test. Temporary externally
  licensed fixtures removed after verification.
- Fixed early half_size selection for sources between one and two preview
  widths. The synthetic case now gets the requested 128-pixel edge, not 96.
- Product regression: freshly built binary passed all 5292 checks after rerunning
  outside the sandbox restriction on creating an isolated clipboard station.
  No tests were skipped; logs in build/raw-core-validation.log. dist unchanged.
- Next: define/document the Windows boost/tone replacement, wire the native
  preview panel and full-resolution confirmation, measure continuous dragging,
  integrate import entry points, finish packaging/license obligations and broader
  camera validation. This step does not deliver a new testable product version.
