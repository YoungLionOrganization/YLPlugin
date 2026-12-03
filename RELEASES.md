# Release status

Latest recorded published GitHub/PyPI/Maven release: **0.1.3**. The last recorded
npm version is **0.1.2**; the 0.1.3 upload failed with E404/write access.
See [publication evidence](docs/publishing.md#version-013-publication).

Main develops **0.1.4 — Presentation Update**, still unreleased. The P1 catalog
foundation was previously verified; new writer, discovery, CLI, language APIs
and end-to-end tests require final same-commit CI verification.
See [candidate notes](docs/releases/v0.1.4.md), [release plan](releases/v0.1.4.json)
and [roadmap](ROADMAP.md). LGPL-3.0-only; container/profile 1.0 and C ABI 1 remain experimental.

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

## Next SDK release: 0.1.4

VERSION and mirrored language metadata describe development 0.1.4. Published
versions remain immutable. Use the [publication sequence](docs/publishing.md):
a successful core CI run and successful language-libraries run for the same
commit are both mandatory before GitHub publication. Registry uploads are
separate authorized operations. No new CI or publication success is claimed.
