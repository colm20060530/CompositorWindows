# Localization (0.1.1)

`src/localization.cpp` owns application UI translations and portable language preferences. English keys remain stable; Simplified Chinese is the initial additional language. `src/localization.h` is the public interface.

- `tr` selects application labels; unknown keys fall back to English.
- `translatedError` handles known validation failures and adds localized context to dynamic system/JSON diagnostics while retaining the original diagnostic.
- UI commands and blend enums remain language-independent. Persisted blend names in `.comp` are always the upstream English schema values.
- `changeLanguage` relabels menus and controls without calling the document-to-inspector sync operation. This preserves uncommitted text and numeric input as well as document revisions, pixel buffers and history.
- Fonts switch between Segoe UI and Microsoft YaHei UI. The native system dialogs retain the Windows system language.
- Portable preference: one `en` or `zh-CN` line in `CompositorWindows.language`, next to the executable. Saving uses a unique sibling temporary file and replacement. No registry/profile preference is written.
- First-run default: a Chinese Windows UI selects Simplified Chinese; other Windows UI languages select English. Missing/invalid preferences use the default. An unwritable location keeps the selected session language and reports that persistence failed.

For another language, extend the Language enum, code parsing, translation catalog, language menu and font choice; add catalog/roundtrip/UI tests for it. Do not translate document payloads, filenames, programmatic command IDs or project schema strings.

Test command-line switches: `--language en|zh-CN`, `--settings <path>`, `--smoke-test <screenshot.png>`. A smoke test without explicit settings uses its own sibling test preference file. `verify.ps1` isolates all fixtures under its own temporary run directory and verifies language restoration in a new process without `--language`.
