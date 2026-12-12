# YLPlugin · architecture

Inspected [ecdf21565a](https://github.com/YoungLionOrganization/YLPlugin/commit/ecdf21565ad86a67d7ee1ad5e0168f3cebcb8dd3) on main. Read [agent rules](AGENTS.md) before editing. Use the IDs in the [roadmap](ROADMAP.md#verification-plan) to select the relevant section.

## System boundary

A build plan produces a container with indexed resources. Presentation descriptors let a reader locate selected documents without loading the payload. Native and language APIs share the contract.

**Local references** — [docs/design/presentation-assets.md](docs/design/presentation-assets.md), [LICENSING.md](LICENSING.md), [ROADMAP.md](ROADMAP.md).

**Verification entry point** — Use CTest, SDK conformance tests and sanitizer builds for reader, ownership or cancellation changes. Check versions and licenses.

Each section identifies the implementation or distribution surface and the behavior to preserve. The two checks are acceptance criteria. They do not certify the baseline.

## 1. Resource planning

[src/build_plan.hpp](src/build_plan.hpp) · [docs/presentation-catalog.md](docs/presentation-catalog.md)

The published catalog contract governs public names and explicit discovery options across SDKs.

### 1.1 Baseline

Compare explicit presentation plans from two SDKs against the same resource tree.

### 1.2 Boundary case

Reject duplicate or malformed resource entries consistently in both SDKs.

## 2. Selective reads

[src/container](src/container) · [tests/presentation.cpp](tests/presentation.cpp)

Final offsets, lengths and digests bind a descriptor to its indexed resource.

### 2.1 Baseline

Trace reads for one requested icon and account for bytes outside the icon.

### 2.2 Boundary case

Corrupt a descriptor range and verify no unrelated payload is returned.

## 3. Full validation

[tests/conformance.py](tests/conformance.py) · [tests/integration.py](tests/integration.py)

Selective discovery cannot certify every resource in the package.

### 3.1 Baseline

Validate a complete generated package against the catalog.

### 3.2 Boundary case

Tamper with an unrequested presentation file and require full validation to catch it.
