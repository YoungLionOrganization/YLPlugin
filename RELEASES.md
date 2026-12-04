# Release status

Latest published release: **[0.1.4](https://github.com/YoungLionOrganization/YLPlugin/releases/tag/v0.1.4)**.
GitHub and PyPI publication succeeded; Maven Central: not yet verified. npm 0.1.4
publication failed with E404/write access. See [publication evidence](docs/publishing.md#version-014-publication).

Main begins **0.1.5 — Encryption Agility**. Metadata, header, TOC and
presentation resources remain public; selectable payload encryption and hybrid
profiles are development goals. No 0.1.5 release or new cipher support is claimed.

Before production use or stable compatibility promises:

* Independently review parser, crypto domain/coverage, extraction and ABI contracts.
* Run extended coverage-guided fuzzing and resolve all findings.
* Extend executed desktop coverage to Windows ARM64 and actual Android/iOS
  SDK/device/lifecycle/low-memory tests. Desktop x86_64/ARM64 coverage is recorded
  for the exact released CI runs, including macOS Intel.
* Implement safe Windows extraction before enabling its native adapter.
* Validate actual host integration with retained v0.5/v0.6/v0.7 RCC fixtures and
  the existing publisher/native trust checks; the migration document alone is
  not evidence that the unmodified LeoMiniGames executable accepts YLPlugin.
* Decide compatibility policy for deferred chunking, runtime/codec extensions and
  a future separately exported shared substrate without changing wire IDs silently.
* Package reviewed dependencies, licenses, symbols and SDK consumers for each OS.

WASM/Python execution, a general C runtime-vtable registration ABI, key hardware
integration, power-loss recovery and YLPkg installation remain separate work.
No placeholder CLI commands claim these features.

## Next SDK release: 0.1.5

Use the [publication sequence](docs/publishing.md) after both same-commit core
and language CI pass. Existing release tags and packages stay immutable.
