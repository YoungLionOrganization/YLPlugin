# YLPlugin roadmap

Status: living plan for the **0.1.4 release baseline** and **0.1.5 development**. Later versions are proposed milestones, not release dates. Container, profile and SDK versions are independent.

The next major product goal is a **plugin front page without a whole-package
read**: discover the icon, README, license, contributing guide, security policy
and related documents from YLSpec, then fetch only the files the host requests.

See the [presentation asset architecture](docs/design/presentation-assets.md)
for the proposed catalog, byte layout, discovery rules, writer algorithm,
compatibility and acceptance criteria.

## Project audit — 2026-12-04

This is a point-in-time assessment, not a claim of newly executed tests. The
review covered repository sources, documentation, releases, commit history and
recorded CI results. No fresh local build, independent registry verification or
security audit was performed.

- Published GitHub release: [0.1.4](https://github.com/YoungLionOrganization/YLPlugin/releases/tag/v0.1.4), 2026-12-04; development milestone: 0.1.5.
- Reviewed main HEAD: `df7ca6bee8529542578fe4f8216ada041f849ac3`
  (2026-11-11); LGPL-3.0-only. No open issues or pull requests were observed.
- Released commit `c5268742aa6a9d42cbe476a48fc9f3bc2d817f3a` passed all thirteen core and SDK CI jobs.
- Registry publication: GitHub and PyPI 0.1.4 published; Maven Central not yet verified; npm 0.1.4 blocked by E404. See [publishing](docs/publishing.md#version-014-publication).

### Implemented baseline and remaining coverage

| Area | Implemented | Remaining / limitation |
| --- | --- | --- |
| Container | Binary .ylplugin, 128-byte header, YLSpec framing, 64-bit offsets, indexed resources, store/Zstd, SHA-256 | Chunked resources, authenticated random access |
| Discovery | Standalone metadata-only reads, exact-range C/C++ and Python readers, metadata APIs in existing SDKs | Selective presentation asset reads, authenticated discovery |
| Compatibility | Multi-host targets, preflight, platform/runtime/API/ABI selection, required/optional permissions | Enforced runtime capabilities, expanded runtime registry |
| Security | Ed25519 signing, AES-256-GCM, resource budgets, cancellation, path validation, controlled Linux/macOS extraction | Windows secure extraction, sandboxing, independent security review |
| Host SDK | C ABI, C++20, Python ctypes, Node-API JS/TS, Java/Kotlin JNI | Rust, Go, C#, Swift, Dart, browser/WASM, other bindings |
| Runtime | Data, optional Qt RCC, restricted native C ABI adapter | Built-in WASM/Python/Lua/JS/JVM execution, general foreign-runtime registration |
| QML | Qt RCC mounting | Host owns engine, services and teardown; not a general QML execution SDK |
| Tooling | Create, convert, metadata, inspect, list, validate, verify, check, extract, sign, encrypt | Project scaffolding, linting, diagnostics, diff, preview and optimization |
| Distribution | Native desktop SDK artifacts and bundled language CLIs; source assets, checksums, provenance, registry workflows | Wider OS/package-manager coverage, npm repair, synchronized release status |
| Integration | RCC conversion and standalone examples | Actual LeoMiniGames host integration and retained legacy-fixture validation |

Existing SDK language support does **not** imply that plugins written in those
languages can execute. Native execution is not a sandbox; metadata permissions
are not operating-system enforcement. Preserve one canonical native parser and
versioned C ABI instead of reimplementing the format independently in each SDK.

### Platform baseline

| Platform | Reviewed coverage |
| --- | --- |
| Linux GNU x86_64 / ARM64 | Tested SDKs and published native targets |
| macOS Intel / Apple Silicon | Tested SDKs and published native targets; native activation not fully exercised |
| Windows x86_64 | Tested SDKs; secure extraction/native activation unsupported |
| Windows ARM64 | No packaged/tested target established |
| Android / iOS | Format/source targets, no validated device SDK claim; external native activation disabled |
| Alpine / musl (including NuraOS targets) | No supported native prebuilt established |
| Browser | No browser SDK; Node-API is not browser-compatible |

Prioritize lightweight builds, optional dependencies, ARM64 and musl targets.
Do not equate successful compilation with runtime or device certification.

### Measured performance baseline

[Recorded Linux benchmark](docs/performance.md) (2026-11-04, x86_64, GCC
14.2.0, 32 MiB plaintext store resource, seven measured iterations):

| Metric | 0.1.2 | 0.1.3 candidate | Reduction |
| --- | ---: | ---: | ---: |
| Median validation latency | 40.85 ms | 28.88 ms | 29.3% |
| Whole-process peak RSS | 50.02 MiB | 18.60 MiB | 62.8% |

Plaintext validation uses at most 1 MiB scratch per active resource, not a
1 MiB total-process memory limit. Plaintext slice verification still hashes
the entire resource. Compressed/encrypted paths retain larger decode buffers.
Metadata-only discovery reads 128 bytes plus the YLSpec frame independently
of unrelated payload size; the virtual 5 GiB test verifies range access, not
a universal wall-clock speedup.

### Immediate maintenance backlog

- [ ] Correct organization npm publishing permissions for the existing package,
  confirm actual registry state, and retry only the missing immutable version
  if it is still absent. Never expose the token or republish successful artifacts.
- [x] Correct stale RELEASES.md and README release/development status.
- [ ] Synchronize remaining Wiki and installation documentation.
- [ ] Generate/check release-status documentation from authoritative version
  and verified publication records; distinguish development, built and published.
- [ ] Extend the current 60-second CI fuzz smoke test with scheduled long-running
  fuzzing, saved corpora, crash minimization and platform-specific security tests.
- [ ] Validate the actual LeoMiniGames loader independently; existing migration
  documentation and RCC examples are not proof of integrated host support.

## 0.1.3 — release baseline

Implemented and verified:

- [x] Header + YLSpec-only metadata reads, including C/C++ and Python range readers.
- [x] Shared native operation exposed to Python, JS/TS and Java/Kotlin.
- [x] Bundled native core and CLI, Python console entry point, npm bin and JVM launcher.
- [x] Bounded-memory plaintext validation, cancellation fixes and Unicode path handling.
- [x] Expanded package metadata, English documentation and Wiki.
- [x] [Seven core CI jobs](https://github.com/YoungLionOrganization/YLPlugin/actions/runs/42384970996)
  and [six SDK/package jobs](https://github.com/YoungLionOrganization/YLPlugin/actions/runs/42384970956) passed.
- [x] Presentation asset architecture and a feasibility experiment using the current native writer.

Remaining release work:

- [x] Finalize 0.1.3 release notes and immutable source/artifact references.
- [x] Publish and verify GitHub, PyPI and Maven 0.1.3 distributions.
- [ ] Complete npm 0.1.3 publication after package token permissions are corrected; see the [publishing record](docs/publishing.md#version-013-publication).

The 0.1.4 source implements catalog declarations, generated locators, selective
reads and language APIs. These are not part of the released 0.1.3 runtime;
final same-commit CI passed and GitHub/PyPI publication succeeded. Keep `read_metadata` strictly metadata-only;
it must never start fetching an icon or document implicitly.

## 0.1.4 — presentation assets v1 (released)

Release update (2026-12-04): P2–P5 passed same-commit core and SDK CI. GitHub and PyPI published; see the registry record for remaining targets.

This milestone is the priority after the current baseline. Use an optional,
versioned YLSpec extension and the existing container 1.0 resource layout.

### P1. Catalog and compatibility contract

- [x] Specify `extensions."xyz.younglion.ylplugin.presentation"`, version `1.0`.
- [x] Define asset IDs, roles, primary selections, package paths, media types,
  formats, text encodings, absolute byte offsets, lengths and SHA-256 hashes.
- [x] Keep file contents outside metadata: no Markdown bodies, image bytes,
  base64/data URLs or embedded document strings in the catalog.
- [x] Separate legacy/missing catalogs, unsupported versions and malformed catalogs.
- [x] Add a proposed-extension schema and positive/negative conformance vectors
  without changing the existing normative profile 1.0 schema prematurely.

The [native parser and schema contract](docs/presentation-catalog.md) now implement
P1 on the 0.1.4 branch. Its [core](https://github.com/YoungLionOrganization/YLPlugin/actions/runs/42976535690)
and [SDK CI](https://github.com/YoungLionOrganization/YLPlugin/actions/runs/42976535599) passed all thirteen jobs.
That result applies to the original P1 foundation. P2–P5 source changes have
since been implemented; final acceptance requires the current test matrix.

Acceptance: metadata alone describes declared front-page files; old packages
remain readable and optional presentation data does not change runtime permissions.

### P2. Deterministic writer and automatic detection

- [x] Detect conventional files during CLI packaging inside an explicit project
  root; document YLPlugin's search precedence instead of claiming GitHub parity.
- [x] Support icon, README, license, contributing, security, code of conduct,
  changelog and notice roles; retain LICENSE/COPYING companions where applicable.
- [x] Support author overrides, role exclusions and disabling automatic detection.
- [x] Snapshot selected inputs, hash their exact bytes and store them as public,
  uncompressed resources. Reuse a matching existing resource instead of duplicating it.
- [x] Compute final catalog locations with a bounded monotone layout calculation.
- [x] Recompute locators on every create/repack/encrypt operation; preserve public
  presentation assets when ordinary runtime resources are encrypted.
- [x] Report missing explicit files, ambiguity, incompatible resource policies,
  size limits and generated-catalog conflicts before publishing output.

Acceptance: identical inputs produce identical unsigned/plaintext output, including
with mixed resource alignments; stale or caller-supplied offsets are never reused.

### P3. Selective reads in the native core

- [x] Add a discovery handle that reads only the header and YLSpec frame.
- [x] List descriptors without reading any asset body or TOC record.
- [x] Read one declared asset by ID through local or custom range I/O, without
  constructing a `Package` or reading the TOC, unrelated payload or signature.
- [x] Check source bounds, independent presentation budgets, cancellation and
  the complete selected asset hash before returning bytes.
- [x] Add explicit catalog-to-TOC consistency checking for hosts choosing full validation.

Acceptance: a virtual 5 GiB source rejects every request outside metadata and the
selected asset; source access volume is independent of unrelated payload size.

### P4. CLI and all SDKs

- [x] Add descriptor listing and explicit asset export commands.
- [x] Expose the same native discovery/read operation through C/C++, Python,
  Node ESM/CJS + TypeScript declarations, Java and Kotlin.
- [x] Preserve byte buffers and exact offsets; add separate versioned presentation
  options instead of changing the existing C limits structure in place.
- [x] Test installed wheels, npm archives and JVM artifacts, not only source imports.

Acceptance: each SDK reads identical selected bytes, has deterministic ownership,
returns the same error categories and performs no import-time binary download.

### P5. Front-page example and release gate

- [x] Add an English host example that lists roles, loads an icon on request and
  loads README/license/security text only when their views are opened.
- [x] Keep Markdown rendering and image decoding in the host; disable executable
  content and implicit remote fetches in the example.
- [x] Cover absent/empty files, hash tampering, invalid locators, mixed alignments,
  duplicate declarations, old-writer repacks and encrypted/signed package behavior.
- [x] Document that checksum-verified preview bytes do not authenticate a publisher.
- [x] Run the platform matrix and publish GitHub/PyPI after P1–P5 pass.
- [ ] Resolve remaining registry publication.

## 0.2.x — richer presentation, after the basic contract stabilizes

- [ ] Localized documents and alternate icons with explicit locale/theme selection.
- [ ] Bounded, declared README image attachments and package-relative link resolution.
- [ ] Host examples for safe SVG/advanced markup policies without adding a renderer
  or network client to the native container core.
- [ ] A separate design for authenticating discovery metadata without scanning
  runtime payloads. The existing whole-prefix signature cannot provide that guarantee.
- [ ] Cache/snapshot integration examples for authenticated registries and HTTP ranges.

These items must preserve explicit reads: discovering metadata must not eagerly
load every preview asset or follow links across the package or network.

## Proposed milestone sequence after 0.1.4

These are proposed SDK release targets, not committed dates or existing features.
Container/profile/extension/ABI versions evolve independently. The presentation
0.2.x backlog above remains in scope. Security prerequisites must land before
any feature that depends on them is enabled or advertised; do not wait for the
named security milestone to fix a security defect.

### 0.1.4 — Presentation Update and maintenance release

- [x] Implement P2–P4 and P5 example/tests; preserve P1 contract/vectors.
- [x] Verify acceptance criteria on the released commit (13/13 CI jobs).
- [x] Add version-controlled release plan and same-commit core/SDK gate while
  preserving verified artifact provenance.
- [ ] Resolve npm publication permission blocker; verify registry state.
- [ ] Publish only after native, CLI and installed SDK conformance passes and
  publication status is accurately recorded for each registry.

### 0.1.5 — Encryption Agility

See [encryption research and architecture](docs/design/encryption-agility.md).
Public header, YLSpec metadata, TOC and presentation resources remain
non-negotiable. Source implementation status (not passing CI evidence):

- [x] Research 14 AEAD suites and distinct key management methods.
- [x] Implement all 14 AEAD selectors, stable suite IDs, legacy AES-GCM
  compatibility and fail-closed readers.
- [x] Implement domain-separated HKDF, strict nonce/tag/size policies and
  fixed payload envelopes for long nonces and tags.
- [x] Implement mixed-resource encryption and named AES-256-GCM +
  ChaCha20-Poly1305 layered profile.
- [x] Expose suite selectors and native capabilities in CLI and all SDKs.
- [x] Add known-answer/negative, mixed, metadata-only and public-preview tests.
- [x] Require all 15 encrypted profiles in SDK packaging builds.
- [ ] Verify final same-commit CI matrix, including every provider and
  installed distribution.
- [ ] Independently review crypto/format migration and measure throughput,
  peak RSS, dependency and package overhead.
- [ ] Design and evaluate HPKE, ML-KEM and other recipient key wrapping
  separately; not implemented by the layered payload profile.
- [ ] Publish only after acceptance and explicit release authorization.

### 0.2.0 — Performance Update

#### Chunk-based resources and streaming

- [ ] Design an explicitly versioned chunked resource layout, with independent
  compressed frames, exact offsets/lengths, configurable chunk sizes (evaluate
  64 KiB–4 MiB), and compatibility with existing unchunked packages.
- [ ] Design authenticated per-chunk integrity (evaluate Merkle proofs rooted in
  trusted signed metadata), independent AEAD where encrypted, unique nonces and
  domain-separated binding to resource identity, chunk index and layout.
- [ ] Support bounded-memory streaming compression/decompression, hashing,
  encryption/decryption, extraction and seekable resource readers.
- [ ] Never expose unauthenticated decrypted content; define verification modes
  and distinguish a verified slice from a verified whole package.
- [ ] Evaluate memory-mapped plaintext resources as an optional optimization,
  with explicit ownership, bounds, immutable snapshots and portable fallback.
- [ ] Introduce bounded content-addressable caching with cancellation, concurrency
  limits, invalidation and resource budgets; do not cache untrusted bytes as verified.
- [ ] Benchmark large texture, audio, video, model and game asset workloads,
  random access, cold/warm reads, concurrent calls, throughput and peak RSS.
- [ ] Add large-file, malformed-chunk, overlap, overflow, truncation, tampering,
  decompression-bomb and cancellation regression tests.

Acceptance: selective reads scale with selected chunks rather than unrelated
payload size; independently authenticated ranges never weaken whole-package
validation. Existing container 1.0 bytes remain readable, and older readers
reject unknown mandatory features explicitly. Publish reproducible benchmark
data instead of universal performance promises.

### 0.3.0 — Runtime Update

#### Modular runtime registry and lifecycle

- [ ] Keep data, native and optional Qt RCC adapters; add a versioned runtime
  registry with explicit host registration and deterministic selection.
- [ ] Prioritize optional WASM and Lua adapters. WASM requires bounded fuel,
  memory, execution time and approved host imports; Lua requires restricted
  libraries, quotas and explicit capabilities, not merely a separate state.
- [ ] Evaluate optional Python, JavaScript and JVM execution adapters; keep
  heavyweight engines outside the minimal container core.
- [ ] Define a versioned C runtime-vtable registration ABI with explicit
  ownership, error handling, cancellation, threading and teardown rules.
- [ ] Support host-defined adapters for game engines, QML services, AI runtimes
  and custom host APIs without implicitly downloading runtimes.
- [ ] Complete secure Windows extraction using handle-based path validation,
  reparse-point defense, private staging and non-replacing publication.
- [ ] Improve session lifecycle, asynchronous host integration, failure cleanup,
  restart policy, dependency handling, mobile background transitions and memory
  pressure handling; retain RCC bytes until actual QML consumers are destroyed.
- [ ] Test failure and cancellation at every lifecycle transition, ABI mismatch,
  dependency resolution policy and repeated load/unload.

Acceptance: no plugin code executes during discovery or preflight; optional
runtimes do not inflate the core dependency footprint. Native activation must
remain explicitly trusted and opt-in, never described as sandboxed.

### 0.4.0 — Security Update

#### Authenticated discovery and capability enforcement

- [ ] Specify separate, versioned discovery authentication that covers canonical
  metadata, required feature identifiers, asset locators and trusted resource/chunk
  commitments; retain existing full-package signature semantics.
- [ ] Define trust-store interfaces, publisher keys, rotation, revocation,
  signature domain separation, rollback/replay policy and unknown-key handling.
- [ ] Bind discovery and later range reads to one immutable package snapshot;
  validate catalog-to-TOC consistency when full validation is requested.
- [ ] Add optional scoped, temporary and revocable grants and required/optional
  capability negotiation while preserving host-defined permission registries.
- [ ] Evaluate host-defined capabilities such as storage.private.read/write,
  network.http, audio.playback and notifications.send; examples are not new
  globally assigned permission IDs.
- [ ] Enforce filesystem, network, CPU/time, memory and storage quotas through
  runtime mediation or operating-system isolation as appropriate.
- [ ] Design a separate-process sandbox for untrusted native plugins where
  supported, with restricted IPC, minimal privileges and fail-closed policy.
  Do not claim that in-process native code can be constrained by metadata.
- [ ] Evaluate hardware-backed key integrations, secret handling and security
  review of parsing, cryptography, extraction and public ABI boundaries.
- [ ] Expand differential and coverage-guided fuzzing; add adversarial tests for
  capability escape, TOCTOU, key confusion, replay, tampered metadata and chunks.

Acceptance: authenticated discovery verifies publisher trust without scanning
unrelated payload, within a documented threat model. Unknown or unauthorized
capabilities fail closed. Clearly distinguish integrity, publisher trust,
compatibility and actual runtime authorization.

### 0.5.0 — Distribution Update

#### Remote plugin streaming

- [ ] Provide optional host/transport adapters and examples for HTTP Range;
  keep the base container parser network-free.
- [ ] Read header and metadata first, load selected presentation assets only
  on demand, preflight against actual host capabilities, then retrieve selected
  platform resources without downloading unrelated platform binaries.
- [ ] Pin immutable package identity using a trusted digest and source snapshot;
  use ETag/If-Match or equivalent transport guards, validate Content-Range and
  handle range-unsupported servers without unbounded fallback.
- [ ] Support resumable reads, retries, cancellation, bounded parallelism,
  verified content-addressable caching and explicit offline behavior.
- [ ] Require authenticated metadata/resource commitments before treating
  partially downloaded data as publisher-authenticated. Whole-prefix
  signatures alone cannot authenticate an isolated range.

#### Delta updates and interoperability

- [ ] Design resource-level diffs and chunk-level delta manifests with source
  and target identity, exact hashes, compatibility checks and signed commitments.
- [ ] Reuse verified unchanged content; download changed resources/chunks only
  where available, with a safe full-download fallback.
- [ ] Reconstruct and validate the exact target artifact, then hand off atomic
  installation, rollback and power-loss recovery to YLPkg or the host.
- [ ] Benchmark actual transfer savings including manifests, patches, signatures
  and protocol overhead. Example: a 500 MiB package with 5% changed data has an
  idealized 25 MiB transfer and 95% saving before overhead, not a guaranteed result.

#### Cross-platform and package distribution

- [ ] Prioritize GNU/musl Linux x86_64/ARM64, Alpine/NuraOS and real Android
  SDK/device tests; add Windows ARM64 and iOS SDK/device coverage as feasible.
- [ ] Evaluate a lower GNU/Linux baseline than manylinux_2_39 and support musl
  artifacts with clearly documented ABI compatibility.
- [ ] Publish native CLI and development libraries separately where appropriate;
  verify clean installation, uninstall, ABI, license and corresponding source.
- [ ] Integrate YoungLion's release convention with version-controlled release
  metadata, per-platform build workflows, immutable checksummed artifacts,
  provenance/SBOM, manual dispatch and explicitly authorized release triggers.
  Registry upload must consume the same tested commit/artifacts, not rebuild.
- [ ] Keep credentials separated, use least privilege and evaluate trusted
  publishing where supported; record publication failures independently.

| Channel | Intended deliverable | Status / priority |
| --- | --- | --- |
| GitHub Releases | CLI, native SDK, source, manifest, checksums | Existing source release; extend native assets |
| PyPI | Python SDK and bundled CLI | Existing |
| npm | JS/TS SDK and CLI | Existing; 0.1.4 upload blocked |
| Maven Central | Java/Kotlin and natives | Existing |
| crates.io | Rust SDK | Planned, after binding |
| NuGet | .NET SDK | Planned, after binding |
| APT/PPA | CLI, runtime and development packages | Planned |
| AUR | CLI and development package | Planned; account/availability dependent |
| Fedora COPR | RPM packages | Planned |
| Alpine APK | CLI and SDK for musl/NuraOS | High priority |
| Homebrew | macOS/Linux CLI and SDK | Planned |
| Scoop / WinGet | Windows CLI | Planned |
| vcpkg / Conan | C/C++ SDK | Planned |
| Go modules | Go SDK | Planned, after binding |
| Flatpak / Snap | Optional future graphical manager | Low priority for library/CLI |

Do not claim registry ownership, external account authorization, or publication
success before verification. Platform runtime policies remain host-specific.

### 0.6.0 — Ecosystem Update

#### Universal language SDK

- [ ] Add Rust (very high priority), C#/.NET and Go (high priority), browser
  WebAssembly SDK (high priority, separate from WASM plugin execution),
  Dart/Flutter, Swift and Lua (medium), PHP (low).
- [ ] Evaluate browser-compatible cryptography, range I/O and WebAssembly build
  constraints rather than reusing Node-API directly.
- [ ] Share one C ABI, common error/ownership contract, exact 64-bit offsets,
  byte buffers, cancellation semantics and language-neutral conformance fixtures.
- [ ] Evaluate generated binding declarations with idiomatic per-language
  wrappers, installed-package tests and documented lifetime/thread-safety rules.
- [ ] Keep all optional bindings and runtimes independently selectable.

#### Developer toolkit

The following CLI names are proposals, not commands available today.

| Command | Intended function |
| --- | --- |
| `ylplugin init` | Scaffold a plugin project and manifest |
| `ylplugin build` | Deterministic project packaging |
| `ylplugin lint` | Validate metadata, resources and authoring conventions |
| `ylplugin doctor` | Diagnose SDK, dependencies and build environment |
| `ylplugin diff` | Compare package versions/resources |
| `ylplugin benchmark` | Reproducible performance measurements |
| `ylplugin tree` | Display resource hierarchy |
| `ylplugin preview` | Explicitly inspect presentation assets |
| `ylplugin optimize` | Analyze/optimize resource storage under explicit policy |
| `ylplugin info` | Concise package/compatibility summary |

- [ ] Add commands incrementally with documented JSON output, deterministic
  exit codes, help, cancellation, fixtures and installed CLI tests.
- [ ] Keep preview rendering outside the core; no implicit code execution,
  network fetches, destructive edits or unsigned trust assertions.
- [ ] Evaluate an optional graphical YLPlugin Manager for development,
  inspection, validation and host-managed lifecycle.

#### Actual YoungLion application integration

- [ ] Start a small real LeoMiniGames host prototype earlier, after the
  applicable trust and preflight prerequisites; do not defer feedback until 0.6.
- [ ] Preserve existing RCC loaders, namespaces and v0.5/v0.6/v0.7 API semantics;
  test retained legacy fixtures and real application activation/teardown.
- [ ] Keep host-native trust checks and explicit publisher/digest approval.
- [ ] Integrate themes, games, mods and non-game plugins through host-specific
  profiles without encoding application-specific permission semantics into core.
- [ ] Define YLPkg handoff for dependency resolution, install/update/remove,
  conflicts/provides, rollback and host runtime installation; preserve opaque
  inner .ylplugin bytes and independently verify inner trust.
- [ ] Evaluate YoungLion Market discovery using authenticated metadata, lazy
  assets, platform selection, safe previews and verified distribution.

### 0.7–0.9 — Stabilization

- [ ] Establish a multi-version compatibility matrix and migration fixtures for
  container, profile, extension, C ABI and SDK versions independently.
- [ ] Run extended fuzz campaigns, sanitizer and adversarial integration tests;
  resolve findings before stability claims.
- [ ] Complete desktop/mobile runtime and low-memory tests, install tests and
  release reproducibility checks, including LGPL corresponding-source obligations.
- [ ] Arrange independent security review and publish its scope, remediation
  status and remaining limitations; audit is not a substitute for ongoing tests.
- [ ] Stabilize documented ownership, errors, cancellation, concurrency,
  resource-budget and extension negotiation contracts.

### 1.0.0 — Stable Standard

- [ ] Freeze explicitly reviewed format/profile/extension and C ABI contracts.
- [ ] Publish versioning, deprecation, migration and compatibility policies,
  normative specifications and cross-language conformance suites.
- [ ] Meet independent security review, reproducible release and production
  readiness gates; keep unsupported platform/runtime combinations documented.

## Proposed YoungLion architecture and scope separation

Preserve YLPlugin's existing C++ core and language bindings. Do not rewrite
the parser or collapse all ecosystem responsibilities into one package.

| Component | Responsibility |
| --- | --- |
| YLSpec | Metadata framing and profile contracts |
| YLContainer (proposed extraction) | Shared binary framing, indexed resources, codecs, cryptographic primitives and low-level I/O |
| YLPlugin | Plugin/mod/theme containers, discovery, host preflight, permissions and adapters |
| YLPkg (future) | Transactional installation, updates, dependencies, conflicts, rollback and maintenance |
| DDM (separate project) | Dynamic data serialization and database architecture; no required YLContainer dependency |
| YLPlugin Manager (proposed) | Optional graphical development/inspection/management client |
| YoungLion Market (future integration) | Distribution and discovery of plugins |

- [ ] Evaluate factoring the existing container/crypto implementation into
  YLContainer only when a second consumer has concrete requirements.
- [ ] Preserve distinct magic values, profile identities and trust semantics;
  do not silently renumber algorithms or change released bytes.
- [ ] Keep metadata-only reads explicit; keep network, UI rendering, execution
  and privileged installation separate from the minimal binary parser.
- [ ] Respect [YLPkg boundaries](docs/ylpkg.md) and DDM's independent design.

## Review assessment and priority queue

The following subjective engineering scores are the December 2026 review's
heuristic assessment, not measured compliance or completion percentages:

| Dimension | Score / 10 |
| --- | ---: |
| Architecture | 8.5 |
| File format | 8.0 |
| Performance | 7.5 |
| Security infrastructure | 6.5 |
| Language SDKs | 8.0 |
| Platform coverage | 6.5 |
| Runtime system | 4.5 |
| Documentation | 8.5 |
| Test infrastructure | 7.5 |
| Distribution | 6.5 |
| Ecosystem integration | 4.0 |
| Production readiness | 4.5 |

Overall qualitative assessment: approximately 6.7/10. Preserve the foundation
and prioritize bounded resource access, optional runtimes, enforced security
and selective remote access rather than a rewrite.

Recommended execution order (cross-references to the checklists above):

1. Resolve npm 0.1.4 publication blocker.
2. Fix RELEASES.md and version/documentation consistency.
3. Complete P2 deterministic writer and detection.
4. Complete P3 selective reads.
5. Complete P4 cross-language presentation APIs.
6. Complete P5 front-page example, conformance and security tests.
7. Integrate applicable YoungLion build/release conventions.
8. Finish remaining 0.1.4 registry publication; GitHub/PyPI published.
9. Build a real LeoMiniGames integration prototype.
10. Specify and benchmark the chunk-based container feature.

Development should follow atomic, incremental English Conventional Commits:
keep independent documentation, tests, features, fixes, refactors and CI
changes separate; keep dependent changes together when necessary for a working
build. Update tests and documentation with each feature. Avoid artificial
commits and never bypass required release gates.

## Toward 1.0

- [ ] Freeze validated container/profile/extension contracts independently of SDK APIs.
- [ ] Establish compatibility and migration tests across released SDK versions.
- [ ] Stabilize public ownership, errors, cancellation and resource-budget interfaces.
- [ ] Complete release reproducibility and corresponding-source checks.
- [ ] Arrange an independent security review before making production assurance claims.

## Scope boundaries

A presentation catalog supports host-built front pages. It does not install a
plugin, infer legal permission from a filename, grant execution rights, replace
preflight, or make a package authentic by hashing its README. YLPkg installation
and runtime adapters remain separate concerns.

## Proposed delivery order

Use the linked checks to identify gaps first. If the current implementation already passes, record the evidence and skip the change. These proposals carry no release commitment.

1. Consolidate resource-plan parsing around the catalog contract. [Checks 1.1 and 1.2](ARCHITECTURE.md#L15-L27)
2. Measure selective reads and bound descriptor validation costs. [Checks 2.1 and 2.2](ARCHITECTURE.md#L29-L41)
3. Qualify full validation and SDK parity for the next development candidate. [Checks 3.1 and 3.2](ARCHITECTURE.md#L43-L55)

## Verification plan

Baseline `ecdf21565a`. Read the [architecture preamble](ARCHITECTURE.md#system-boundary) and [agent rules](AGENTS.md). These proposed checks track evidence separately from feature delivery. Existing release plans and policies retain their priority.

Start with 1.1. Use its baseline for downstream comparisons. Within each group establish the normal case before the edge case. Record revision, environment, path, input and observed result beside each completed leaf. Keep partial work open and add child IDs without renumbering. Recheck parents after every change.

- [ ] 1.0 Resource planning — [contract](ARCHITECTURE.md#L15-L19)
  - [ ] 1.1 Compare explicit presentation plans from two SDKs against the same resource tree. [Evidence criteria](ARCHITECTURE.md#L21-L23)
  - [ ] 1.2 Reject duplicate or malformed resource entries consistently in both SDKs. [Evidence criteria](ARCHITECTURE.md#L25-L27)

- [ ] 2.0 Selective reads — [contract](ARCHITECTURE.md#L29-L33)
  - [ ] 2.1 Trace reads for one requested icon and account for bytes outside the icon. [Evidence criteria](ARCHITECTURE.md#L35-L37)
  - [ ] 2.2 Corrupt a descriptor range and verify no unrelated payload is returned. [Evidence criteria](ARCHITECTURE.md#L39-L41)

- [ ] 3.0 Full validation — [contract](ARCHITECTURE.md#L43-L47)
  - [ ] 3.1 Validate a complete generated package against the catalog. [Evidence criteria](ARCHITECTURE.md#L49-L51)
  - [ ] 3.2 Tamper with an unrequested presentation file and require full validation to catch it. [Evidence criteria](ARCHITECTURE.md#L53-L55)
