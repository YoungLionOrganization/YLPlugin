# YLPlugin container 1.0 (experimental draft)

## Direct YLSpec discovery

The existing format layout supports reading only the 128-byte header and the
YLSpec frame located at offset 128. SDK 0.1.3 adds dedicated operations that use
this layout without parsing the table of contents or reading payload/signature
regions. This is an additive SDK feature; the container format and profile stay
at 1.0. See [metadata-only reads](metadata-only.md) for exact read scope, limits,
all language entry points and trust boundaries.

Normative language: English. MUST, MUST NOT and SHOULD are requirements.
This draft is implemented by library 0.1.0; it is not a stable or audited release.
The container, YLSpec frame, plugin profile, SDK ABI, runtime ABI and host API
have independent versions. No YLPkg installation is required.

## Byte contract

All unsigned integers are little endian. Structures MUST be serialized by field,
never by copying a compiler struct. Header size is 128 bytes:

| Offset | Size | Value |
|---:|---:|---|
| 0 | 8 | `59 4c 50 4c 55 47 00 00` (`YLPLUG\0\0`) |
| 8 | 2 | container major = 1 |
| 10 | 2 | container minor = 0 |
| 12 | 4 | header bytes = 128 |
| 16 | 8 | mandatory features: Zstd=1, encrypted records=2, signature=4 |
| 24 | 8 | exact file length (trailing bytes forbidden) |
| 32 | 8 | metadata offset = 128 |
| 40 | 8 | metadata frame length |
| 48 | 8 | TOC offset = align8(metadata end) |
| 56 | 8 | TOC length |
| 64 | 8 | record count |
| 72 | 8 | payload offset = align8(TOC end) |
| 80 | 8 | payload length, including alignment gaps |
| 88 | 8 | signature offset, or zero |
| 96 | 8 | signature length = 128, or zero |
| 104 | 24 | reserved zero |

Unknown mandatory bits, versions or nonzero reserved bytes MUST fail closed.
Every region MUST fit the declared and physical file length using subtraction
checks before addition. Payload ends at EOF or the signature. Metadata is an
unmodified YLSpec 0.1 frame from `yl_pack`; its 32-byte header precedes a variable
length UTF-8 TOML 1.1 document. `yl_read_at` receives the exact frame region;
its consumed size MUST equal the declared metadata length. Metadata is public.

## Indexed records

TOC consists of `record_count` records sorted by bytewise ASCII resource path.
Each record is `align8(128 + path_len + media_len + variant_len + key_id_len)`
bytes. Strings follow the fixed part in that order, without NUL terminators.
String lengths are u16; path is 1..1024 bytes; other strings are 0..255 bytes
(media is nonempty). Padding and reserved bytes MUST be zero.

| Offset | Size | Field |
|---:|---:|---|
| 0 | 4 | total record bytes |
| 4 | 1 | compression: store=0, Zstd=1 |
| 5 | 1 | encryption suite ID; see authenticated encryption table |
| 6 | 1 | extraction: auto=0, direct-required=1, extract-required=2 |
| 7 | 1 | reserved |
| 8 | 8 | absolute payload offset |
| 16 | 8 | stored size |
| 24 | 8 | plaintext uncompressed size |
| 32 | 4 | alignment: power of two, 8..4096 |
| 36 | 2 | path length |
| 38 | 2 | media type length |
| 40 | 2 | platform/runtime variant association length |
| 42 | 2 | encryption key ID length |
| 44 | 4 | reserved |
| 48 | 32 | SHA-256 of decoded plaintext |
| 80 | 12 | 12-byte inline nonce, or zeros |
| 92 | 16 | 16-byte inline tag, or zeros |
| 108 | 20 | reserved |

Payload records MUST appear in TOC order at the next aligned offset. Gaps MUST
be zero. Duplicate paths, case-insensitive aliases and file/directory prefix
collisions MUST be rejected. Paths use portable ASCII `[A-Za-z0-9._/-]`, no
absolute paths, empty/dot/dot-dot components, trailing dot, Windows device names,
colon, backslash or components exceeding 255 bytes. Symlinks/hardlinks and
executable mode bits have no wire representation. Empty resources are allowed.

Readers MUST bound TOC/metadata/count, each decoded record and the aggregate
decoded size before allocating or decompressing. Defaults: metadata 16 MiB,
TOC 8 MiB, 16384 records, individual decoded/stored record 64 MiB, aggregate
1 GiB, expansion ratio 256 with a 1 MiB allowance. Limits are host-configurable.
A package may exceed 4 GiB using multiple records and increased aggregate limits;
offsets and I/O are 64-bit. Streaming is per record; arbitrary-size single-record
decoding and chunked resources are not implemented in 1.0.

Store MUST have stored_size minus suite-specific envelope/marker overhead == plaintext_size. Zstd MUST contain exactly one
complete standard frame, no trailing/concatenated frames or dictionaries; its
known content size MUST match plaintext_size. Decoding MUST respect output and
window limits. RCC defaults to store to avoid double compression.

## Authentication and confidentiality

Encryption protects the encoded record (compressed if compression is enabled). Nonces MUST be generated with the
cryptographic RNG independently for each encryption, never derived from a path.
AAD is the complete TOC record with bytes 92..107 zeroed, including strings and
padding. A 32-byte key is supplied by a synchronous host callback keyed by key
ID. Authentication MUST complete before decompression or releasing plaintext.
SHA-256 MUST match before decoded bytes are returned. Metadata contains no keys.
Repacking encrypted records generates fresh nonces. Encryption is not perfect DRM.

### 0.1.5 development: authenticated encryption suite registry

The following IDs are assigned by this development implementation. ID 1
preserves the exact 0.1.4 byte/key contract; unknown IDs fail closed.
The existing 128-byte TOC record is unchanged. Older indexed readers reject
new IDs, while metadata-only readers continue to work. Header, YLSpec frame,
TOC and declared presentation resources MUST remain plaintext.
No key or password is stored in metadata.

| ID | Canonical selector | Key bytes | Nonce bytes | Tag bytes | Payload overhead |
|---:|---|---:|---:|---:|---:|
| 0 | none | 0 | 0 | 0 | 0 |
| 1 | aes-256-gcm | 32 | 12 | 16 | 0 |
| 2 | chacha20-poly1305 | 32 | 12 | 16 | 0 |
| 3 | aes-128-gcm | 16 | 12 | 16 | 0 |
| 4 | aes-192-gcm | 24 | 12 | 16 | 0 |
| 5 | aes-128-ccm | 16 | 12 | 16 | 0 |
| 6 | aes-256-ccm | 32 | 12 | 16 | 0 |
| 7 | aes-128-gcm-siv | 16 | 12 | 16 | 0 |
| 8 | aes-256-gcm-siv | 32 | 12 | 16 | 0 |
| 9 | aes-256-ocb | 32 | 12 | 16 | 0 |
| 10 | aes-256-siv | 64 | 12 (in AAD) | 16 | 1 |
| 11 | xchacha20-poly1305 | 32 | 24 | 16 | 40 |
| 12 | aegis-128l | 16 | 16 | 32 | 48 |
| 13 | aegis-256 | 32 | 32 | 32 | 64 |
| 14 | ascon-aead128 | 16 | 16 | 16 | 32 |
| 15 | aes-256-gcm+chacha20-poly1305 | 32 + 32 | 12 + 12 | 16 + 16 | 56 |

Let E be the encoded resource bytes (store or one Zstd frame), L its byte
length, R the exact TOC record with bytes 92..107 zeroed, and M the 32-byte
master key from the callback. All concatenations below are byte concatenations;
stage constants are single bytes. Every encrypted record requires a key ID.
ID 0 requires no key ID and zero nonce/tag. L plus overhead MUST equal stored
size; for store L MUST equal decoded size. Size and expansion limits MUST use
L for compressed-byte ratio and stored size for allocation. CCM limits L to
0xffffff (12-byte nonce, L-field of 3 bytes); encoded encrypted inputs also
obey the native INT_MAX-64 limit.

**Key schedule.** ID 1 uses M directly. All IDs 2–14 use HKDF-SHA256
(RFC 5869 extract-and-expand) with IKM M, salt = 32 zero bytes, info =
ASCII `YLPlugin/payload/<selector>/v1` without terminating NUL, output length
from the table. Exception for ID 2: info is exactly
`YLPlugin/payload/ChaCha20-Poly1305/v1` (case-sensitive, compatible with the
initial ID 2 implementation). ID 15 uses two independent HKDF outputs as
specified below. Keys MUST be cryptographically random 32-byte master keys,
not raw passwords. Host key rotation/usage limits are mandatory deployment
responsibilities; random nonce collisions are not mathematically impossible.

**Inline profiles, IDs 1–9.** Generate the 12-byte TOC nonce before forming R.
AEAD encrypts E with nonce and AAD R; place 16-byte tag in TOC tag field and
ciphertext in payload. Authentication MUST complete before decoded bytes escape.
No change to legacy ID 1.

**SIV, ID 10.** Generate 12 random bytes in the TOC nonce field (included in
R). AES-256-SIV means two AES-256 component keys (64-byte total RFC 5297 key).
Pass R as a single associated-data component, no separate external IV.
Encrypt byte 0x01 followed by E; store the resulting ciphertext in payload,
SIV in TOC tag field. On decrypt verify tag, require marker 0x01, then remove
it. This explicit marker permits empty E even on providers that reject an
empty SIV data update. The marker adds one stored byte.

**Envelope profiles, IDs 11–14.** TOC nonce and tag fields MUST be all zero.
Generate a nonce N of the exact length from the table. AEAD encrypts E with
nonce N and AAD `R || 0x00 || N`. Payload is `N || tag || ciphertext`, no
additional length fields. Use full 256-bit tags for AEGIS (RFC 10032) and
the NIST SP 800-232 Ascon-AEAD128 variant, not the older Ascon-128a wire format.

**Fixed layered hybrid, ID 15.** TOC nonce/tag fields MUST be all zero.
Generate independent 12-byte nonces N1,N2. K1,K2 are 32-byte HKDF-SHA256
outputs with the same IKM/salt as above, info exactly
`YLPlugin/payload/hybrid/aes-256-gcm+chacha20-poly1305/inner/v1` and
`YLPlugin/payload/hybrid/aes-256-gcm+chacha20-poly1305/outer/v1`.
Inner AES-256-GCM encrypts E with K1,N1 and AAD `R || 0x01 || N1 || N2`,
producing C1,T1. Outer IETF ChaCha20-Poly1305 encrypts C1 with K2,N2 and AAD
`R || 0x02 || N1 || N2 || T1`, producing C2,T2.
Payload = `N1 || N2 || T1 || T2 || C2` (56-byte overhead). On read verify
outer tag first, then inner tag, then decompress/hash-check. Never return
intermediate plaintext. This is a single-master-key layered profile, not a
two-recipient KEM or security multiplication claim.

Providers MUST NOT be silently substituted. Missing algorithms return
UNSUPPORTED. A known suite can be indexed for discovery without a provider;
preflight must report it unsupported for execution. Invalid envelope lengths,
reserved fields, missing key, wrong key, modified nonce/tag/AAD/ciphertext and
unknown suite IDs fail closed. Format remains experimental until conformance
and independent cryptographic review.

The optional 128-byte signature block is:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 8 | `YLSIG\0\0\0` |
| 8 | 4 | algorithm = 1 |
| 12 | 4 | reserved zero |
| 16 | 32 | ASCII key ID, NUL padded (1..31 bytes) |
| 48 | 8 | signed prefix length = signature_offset + 64 |
| 56 | 8 | reserved zero |
| 64 | 64 | Ed25519 signature |

Algorithm 1 signs `"YLPlugin-SHA512-Ed25519-v1\0" || SHA512(prefix)` using
ordinary Ed25519; it is explicitly NOT Ed25519ph. Prefix is every byte from
offset zero through the first 64 bytes of the signature block. Thus all header,
YLSpec, TOC, padding, stored payload, key ID and algorithm bytes are authenticated.
Verification uses a host trust callback that supplies the public key and rejects
revoked/unknown keys. Cryptographic validity alone grants no publisher, permission
or native execution authorization. Unsigned is a distinct state. Hosts MUST
require successful verification when their policy requires signatures; inspection
and hashing alone do not authenticate a package.

## Publication and recovery

Writers build a new sibling temporary file and publish without replacing an
existing destination. Failed writes MUST leave no partially published package.
Truncated files MUST fail validation; there is no salvage-and-execute mode.
Builds using store/Zstd and no encryption/signature randomness are reproducible
for identical ordered metadata and resource inputs. Signatures are deterministic;
encrypted outputs intentionally are not.

## SDK evolution without a wire change

SDK 0.1.1 adds language frontends and examples but does not change any header,
record, algorithm ID or profile rule above. Host-language JSON is internal
argument/report transport only. Each frontend delegates container decoding,
validation, hashing, encryption and signatures to the same native implementation.
Binary conformance remains defined by this specification and published vectors.
