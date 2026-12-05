# Presentation catalog contract — 0.1.4

Status: experimental released implementation, 0.1.4. The writer, selective discovery, CLI and SDKs passed all thirteen CI jobs. See [publication status](publishing.md#version-014-publication) for registry availability.

## Storage and versioning

The catalog is the value of `extensions."xyz.younglion.ylplugin.presentation"` in
a YLSpec document. It contains descriptors only. File contents remain separate
container resources. Container/profile 1.0 and YLSpec 0.1 framing stay unchanged.
The extension is optional; absence means no presentation catalog was declared.

For version `1.0`, the catalog accepts exactly `version`, `assets` and optional
`primary`. Unknown catalog versions produce an unsupported result when explicitly
parsed. Unrelated optional extensions remain inert. The parser does not register
a runtime, grant permissions or change plugin-profile validation.

## Descriptors

`assets` is an array sorted strictly by ASCII `(role, id)`. IDs are unique, 1..255
ASCII letters, digits, dots, underscores or hyphens. Supported roles are `icon`,
`readme`, `license`, `contributing`, `security`, `code_of_conduct`, `changelog`,
and `notice`. Each descriptor has these exact fields:

| Field | Contract |
|---|---|
| `id`, `role` | Identifier and one supported role |
| `resource` | Portable container path, 1..1024 bytes; native `safe_path` rules apply |
| `media_type`, `format` | Supported pair below |
| `encoding` | Required `utf-8` for documents; absent for icons |
| `offset` | Nonnegative signed-64 integer, divisible by 8; absolute package position |
| `length` | Nonnegative signed-64 integer; exact stored/plaintext byte length |
| `sha256` | Exactly 64 lowercase hexadecimal characters |

Inline document/image bodies and unknown fields are rejected. Icons accept
`png`/`image/png`, `webp`/`image/webp`, or `jpeg`/`image/jpeg`, with nonzero length.
Other roles accept `markdown`/`text/markdown` or `text`/`text/plain`, encoded as
UTF-8. Empty documents use the SHA-256 of empty bytes, not an arbitrary checksum.

`primary` maps a supported role to an existing ID of that same role. Several
license documents can coexist; the primary selection is a UI preference, not
legal interpretation. The role does not imply an SPDX license expression.

Repeated physical resources are allowed only as exact aliases: package path,
range, hash, media type, format and encoding must agree. Distinct resources must
not overlap. Case-aliased paths and file/directory prefix collisions are rejected.
Zero-length ranges do not consume bytes or create an overlap by themselves.

The native default limits are 64 entries, 1 MiB per document, 2 MiB per icon and
16 MiB aggregate declared bytes. Aliases still count toward declaration budgets.
Custom `PresentationLimits` can lower or raise these budgets. Source metadata
must be parsed under its own YLSpec/document limits before catalog validation.

## Native C++ API

```cpp
#include <ylplugin/presentation.hpp>

// document is a caller-owned, already parsed yl_document.
auto catalog = ylp::parse_presentation_catalog(document);
if (catalog) {
    for (const auto& asset : catalog->assets) {
        // asset.offset and asset.length are exact uint64_t values.
        // asset.hash owns the 32 bytes represented by sha256.
    }
}
```

The result owns its strings and buffers and survives destruction of the source
document. A missing namespace returns `std::nullopt`. Unsupported versions throw
`Code::unsupported`; malformed declarations throw `Code::invalid_metadata`;
exceeded budgets throw `Code::resource_limit`.

This function performs **no file I/O**. It does not check a container's physical
size/payload bounds, inspect the TOC, compare resource bytes to hashes, validate
the plugin profile or authenticate a publisher. A valid catalog declaration is
not a valid/verified package. Use the separate discovery API below for checked ranges and selected bytes.
The declaration parser remains a no-I/O operation.

## Authoring schema and vectors

[schemas/presentation.schema.json](../schemas/presentation.schema.json) validates
the catalog object, not the whole YLSpec envelope. The existing plugin schema
continues to define the envelope/profile; this schema does not change profile 1.0.
Schema defaults match native budgets. Native validation is authoritative for
unique IDs, primary references, ordering, portable-path details, aliases,
overlaps and aggregate limits.

JSON Schema treats a JSON number such as `4096.0` as an integer mathematically.
YLSpec retains TOML's integer/float type distinction, so the native validator
rejects a floating offset even when its numeric value is integral. Producers
must supply actual integers and preserve their exact values across languages.

Shared [vectors](../tests/presentation/catalog-cases.json) record structural
schema expectations separately from native error codes. The native test builds
YLSpec values through YLSpec's own API; it does not add a second container parser.
Positive declaration fixtures do not claim to contain matching file bytes.


## Build and use the presentation catalog

```sh
ylplugin create --manifest plugin.ylspec --root resources --project-root . --output plugin.ylplugin
ylplugin presentation plugin.ylplugin --json
ylplugin asset plugin.ylplugin --asset readme --output preview.md
ylplugin presentation-check plugin.ylplugin
```

Automatic detection is opt-in with an explicit project root. Documents search
root, .github, docs; icons search root, assets, icons, .github. Candidate names
are bounded and ASCII case-insensitive; ambiguous aliases, links/reparse points
and unsafe paths are rejected. A build report lists selected and skipped files.
Up to 16384 directory entries per search directory are considered. LICENSE and
COPYING companions can coexist.

`--presentation-plan roles.json` selects a source path, list or null to exclude
a role. An object can map a source name to a portable package resource:

```json
{
  "icon": "assets/logo.png",
  "readme": {"source":"docs/Overview.md","resource":"docs/README.md"},
  "license": ["LICENSE", "COPYING"],
  "security": null
}
```

`--no-presentation` disables detection; it does not erase an explicit catalog
from the author manifest. Compatible public/store input resources are reused;
incompatible compression/encryption/variant/extraction policies are errors.
Unmapped new paths start with presentation/. The project root must be trusted
author input and not changed concurrently. Text must be valid UTF-8 without
NUL; PNG/WebP/JPEG signatures are checked, not fully decoded.

The writer generates offsets and hashes from staged bytes and recomputes them
on repacking/encryption. Explicit valid catalog declarations select resources;
caller locators are not reused. Private build staging contains pre-encryption
bytes where encryption is requested; use a trusted private build directory
and consider abandoned staging after abnormal termination. Signing appends a
block without moving resources. Older writers cannot regenerate locators.

## Selective discovery API

```cpp
#include <ylplugin/presentation.hpp>
ylp::PresentationDiscovery preview("plugin.ylplugin");
if (preview.catalog()) {
    auto bytes = preview.read("readme");
}
ylp::Package full("plugin.ylplugin");
ylp::check_presentation_toc(full);
```

The size + reader constructor retains an exact-range source; keep it immutable
for the handle lifetime. Discovery reads header/YLSpec only; listing is read-free.
Selected reads check the full asset hash, bounds, cancellation and encoding.
C ABI exposes `ylp_presentation_open[_reader]`, `ylp_presentation_catalog`,
`ylp_presentation_read`, `ylp_presentation_close` and
`ylp_presentation_check_toc`. Independent `ylp_presentation_limits` preserve
the existing C limits structure; free returned buffers with `ylp_buffer_free`.

```python
from ylplugin import Library
with Library().presentation("plugin.ylplugin") as p:
    print(p.catalog)
    readme = p.read("readme")
```

```js
import {Presentation} from '@younglionorganization/ylplugin';
const p = new Presentation('plugin.ylplugin');
try { console.log(p.catalog); const bytes = p.read('readme'); }
finally { p.close(); }
```

```java
try (var p = YLPlugin.openPresentation("plugin.ylplugin")) {
    System.out.println(p.catalog());
    byte[] bytes = p.read("readme");
}
```

```kotlin
openPresentation(Path.of("plugin.ylplugin")) { p ->
    println(p.catalog())
    val bytes = p.read("readme")
}
```

Python also has `presentation_reader(size, reader)`; Node and JVM offer local
persistent handles and standalone convenience functions (each opens separately).
JS native results use bigint for large offsets; Java uses exact Long/BigInteger.
CLI/C JSON consumers must preserve integer precision themselves.

Catalog scope is presentation-catalog and integrity_status UNVERIFIED.
Selected bytes are hash-checked, not publisher-authenticated. Explicit TOC
agreement checks index attributes and locators, not content or publisher trust.
Full package validation (CLI `validate` and SDK validation) requires catalog/TOC
agreement for version 1.0 and checks each public asset's hash and basic
format/UTF-8 contract without requesting a preview key. An unknown version
of this namespace fails full validation as unsupported; metadata-only access
remains available. No catalog is required for legacy packages.
Full validation, signature verification and preflight are separate. Rendering
belongs to the host; never execute markup, fetch links or decode unbounded images.
See [lazy front-page example](../examples/presentation/README.md).
