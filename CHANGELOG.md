# Changelog

## 0.1.5 — unreleased

* Begin encryption-agility design; retain public metadata and presentation assets.
* Add the initial native ChaCha20-Poly1305 suite with HKDF domain separation,
  per-resource selection and mixed AES/ChaCha regression coverage.
* Implement all 14 researched AEAD suite paths plus a fixed layered AES-GCM/ChaCha
  profile, stable IDs, long nonce/tag envelopes and strict size checks.
* Integrate pinned upstream Ascon, optional libsodium and OpenSSL EVP providers;
  expose capability discovery in all SDKs and CLI.
* Add known-answer and adversarial tests, full provider SDK packaging gate,
  public metadata/preview tests and updated byte specification. CI pending.

## 0.1.4 — 2026-12-04

* Added experimental native C++ presentation-catalog declaration validation,
  independent byte/count limits and an authoring JSON Schema with shared vectors.
* Validates primary selections, exact integer positions, formats, hashes, aliases
  and overlaps without any file I/O.
* Added deterministic presentation writer, explicit project-root detection,
  role mappings/exclusions, snapshot-based offsets/hashes and public asset
  preservation across encryption and repacking.
* Added bounded local/range discovery, hash-checked single-asset reads,
  UTF-8/format-signature checks and explicit catalog-to-TOC agreement.
* Added C/C++/Python/Node/TypeScript/Java/Kotlin APIs and CLI presentation,
  asset and presentation-check commands with independent presentation limits.
* Added a lazy host example, virtual 5 GiB range tests, mixed alignment,
  encryption/signing, and installed wheel/npm/staged JAR checks.
* Added version-controlled release plan and same-commit core/SDK release gate.
  All thirteen CI jobs passed; GitHub and PyPI published. See [publication status](docs/publishing.md#version-014-publication).


## 0.1.3

### Added

* Standalone metadata discovery in C/C++, Python (including custom range readers),
  JS/TS and Java/Kotlin, plus `ylplugin metadata`. Reads only the 128-byte header
  and YLSpec frame, without TOC, payload or signature reads. Returns canonical
  TOML with explicit unverified discovery scope in CLI JSON.
* Platform Python wheels include the matching native executable and a pip console
  entry point (`ylplugin` / `python -m ylplugin`). npm supplies a native CLI `bin`;
  JVM native resources include an executable with a Java `Cli` launcher.
* Expanded PyPI author/maintainer metadata, keywords, classifiers, project links
  and installation/API description following the YLSpec package conventions.

### Fixed

* Node file opens reject unpaired UTF-16 surrogates instead of silently opening
  a filename containing the Unicode replacement character. Valid Unicode paths remain supported.
* Bundled Windows CLI uses Unicode arguments and UTF-8 filesystem conversion,
  preserving non-ASCII plugin paths across Python/npm/JVM launchers.
* Core file-open diagnostics use UTF-8 instead of the Windows local code page;
  opening/building valid Unicode paths no longer fails while preparing an error message.
* C++/Node slice reads honor cancellation on empty resources and after the
  final reader callback. Validation checks cancellation before metadata work.
* Existing CMake build directories reconfigure when `VERSION` changes, keeping
  native runtime versions synchronized with language package metadata.

### Performance

* Plaintext store validation hashes the complete resource in requests of at most
  1 MiB instead of allocating a resource-sized output buffer. Compressed/encrypted
  resources retain their existing decode/authentication path.
* Slice scratch buffers scale down for small resources and are empty for empty records.
* Added an isolated-process validation benchmark and regression coverage for full
  payload integrity, bounded reads, cancellation and Unicode path handling.

### Documentation

* Added a versioned roadmap and proposed presentation catalog architecture for
  auto-detected icons/documents and explicit, bounded single-asset reads.
  This records planned work; the runtime feature is not implemented yet.

* Added performance, troubleshooting and contribution guides.
* Corrected source-install versus platform-wheel instructions and outdated
  publication/build statements. Published installation examples remain on 0.1.2.

## 0.1.2 — 2026-11-04

LGPL-3.0-only license texts, SPDX source notices, package metadata, source archives
and corresponding-source build instructions. Published on GitHub, npm, PyPI and Maven Central.

## 0.1.1 — 2026-11-04

Native JS/TS, Java/Kotlin and Python SDK packaging; data/WASM/native examples,
registry publication workflows and expanded documentation. File format/profile remain 1.0.

## 0.1.0

Initial experimental C/C++ core, C ABI, CLI, Python facade, signatures, encryption,
host preflight, native/data adapters and optional RCC support. See the historical release notes.
