# Encryption agility — v0.1.5 development

Status: research and initial core implementation. Only AES-256-GCM is in the 0.1.4
release. Candidate suites below are not advertised as implemented until native
known-answer, adversarial and platform tests pass. SDK version 0.1.5 is not
a release or a claim of independent security audit.

## Mandatory public discovery

Header, the exact YLSpec frame, the TOC, presentation catalog and every declared
presentation resource remain plaintext. Preview resources must also be store
(uncompressed), variant-free and separately readable. Only ordinary payload
records may be encrypted, with per-record opt-in. Do not encrypt metadata
even for a hybrid or licensed package; never place keys, passwords or private
license material there. Public paths, sizes and plaintext SHA-256 values leak
information about content; document this explicitly. Signatures and authorized
publisher trust remain separate. Hash-checked previews are not publisher
authentication. Header + metadata discovery must not read TOC, ciphertext,
signatures or keys. No automatic network requests.

## Candidate catalog

A suite is a specific cipher/mode/key size, not a claim of a distinct primitive.
The existing default remains AES-256-GCM. Keep implementations in established
libraries, not custom cipher implementations.

| Candidate AEAD suite | Key bytes | Nonce bytes | Tag bytes | Provider / status |
|---|---:|---:|---:|---|
| AES-256-GCM | 32 | 12 | 16 | Existing OpenSSL EVP, legacy ID 1 |
| ChaCha20-Poly1305 (IETF) | 32 | 12 | 16 | OpenSSL EVP, initial implementation ID 2; CI pending |
| AES-128-GCM | 16 | 12 | 16 | OpenSSL EVP; domain-separated key |
| AES-192-GCM | 24 | 12 | 16 | OpenSSL EVP; domain-separated key |
| AES-128-CCM | 16 | 12 | 16 | OpenSSL EVP; 24-bit length bound |
| AES-256-CCM | 32 | 12 | 16 | OpenSSL EVP; 24-bit length bound |
| AES-128-GCM-SIV | 16 | 12 | 16 | RFC 8452, OpenSSL 3.2+ optional |
| AES-256-GCM-SIV | 32 | 12 | 16 | RFC 8452, OpenSSL 3.2+ optional |
| AES-256-OCB | 32 | 12 | 16 | OpenSSL default provider when available; not universal |
| AES-256-SIV | 64 | no external nonce required | 16 | RFC 5297; OpenSSL naming denotes AES component size; derive 64 bytes |
| XChaCha20-Poly1305 | 32 | 24 | 16 | libsodium optional; extended nonce |
| AEGIS-128L | 16 | 16 | 32 | libsodium 1.0.19+ optional; choose full tag |
| AEGIS-256 | 32 | 32 | 32 | libsodium 1.0.19+ optional; choose full tag |
| Ascon-AEAD128 | 16 | 16 | 16 | NIST SP 800-232; vetted conforming library required |

CCM with a 12-byte nonce supports at most 2^24-1 bytes of message; enforce
before allocation or provider calls. GCM-SIV/SIV mitigate accidental nonce
reuse under their respective security bounds, not arbitrary misuse. SIV may
leak equality for repeated inputs. OCB and optional providers require exact
availability checks; do not silently substitute algorithms. AEGIS and Ascon
need independent portability, license and known-answer review. OpenSSL 3.0
remains the baseline; never claim 3.2-specific suites on 3.0. AES128/192/256
are parameter variants, not three independent primitive families.

## Key management methods (not payload cipher substitutes)

- AES-KW/AES-KWP (RFC 3394 / RFC 5649) for wrapping randomly generated DEKs.
- HPKE (RFC 9180) with X25519/HKDF-SHA256 or P-256/HKDF-SHA256 and a supported
  AEAD to deliver a DEK to a recipient. Use a conforming implementation.
- RSA-OAEP with SHA-256 and a reviewed minimum RSA key policy for optional
  legacy recipient interoperability; only wrap keys, never bulk payload.
- ML-KEM-768 / ML-KEM-1024 (FIPS 203) for post-quantum key encapsulation;
  only through a vetted implementation with published test vectors.
- Classical + post-quantum hybrid KEM profiles require a reviewed standardized
  combiner, transcript binding and recipient key validation. Do not simply
  concatenate arbitrary shared secrets without a specified KDF/context.

Argon2id (RFC 9106) is a password KDF, not encryption. If introduced, store
only public salt/parameters, cap memory/time before work, derive a wrapping key,
and distinguish password-based security from random-key security. HKDF
(RFC 5869) is key derivation, not a cipher.

## Three meanings of hybrid

1. Mixed resources: package contains records protected by different suites or
   no encryption. Each resource has one explicit suite/key ID, no implicit
   downgrade. Public preview records always use none.
2. Layered payload: only allow named reviewed profiles (initial candidate
   AES-256-GCM + ChaCha20-Poly1305), with independent keys, nonces and tags,
   a canonical authenticated profile transcript, exact reverse decryption,
   bounded overhead and no release of unauthenticated plaintext. Do not claim
   that composing two algorithms doubles security. Do not allow unlimited
   caller-chosen cipher chains. Enable only after review and test vectors.
3. Envelope encryption: a random content DEK protects the resource; one or
   more recipient key encapsulations/wrappings protect that DEK. Multi-recipient
   OR policy is distinct from a hybrid KEM requiring both components. Store
   recipient descriptors and ciphertexts, never plaintext keys.

## Format strategy

Legacy record ID 0 means none; ID 1 is AES-256-GCM with the exact existing raw
32-byte key and TOC AAD. Preserve its wire bytes and read behavior. New IDs
must be explicit and never reused. Suites fitting 12-byte nonce / 16-byte tag
and existing equal-length stored ciphertext can use the existing record fields
after a specified derivation and test vectors. Old readers reject unknown IDs;
metadata-only reads remain independent. Nonces are fresh cryptographic RNG
output, not path-derived. Enforce per-key usage bounds and rotate keys.
New suites must domain-separate keys from legacy AES and other suites using a
standard KDF. Never truncate a shared raw key arbitrarily across suites.

For extended nonce/tag or hybrid/envelope profiles, design a separately
versioned bounded resource envelope and feature contract before assigning wire
IDs. Bind suite/profile IDs, canonical TOC record (tag slots zeroed), stage
order, nonce/tag lengths and resource identity to authentication. Authenticate
envelopes before decompression/returning data. Define exact offsets, stored
sizes, allocation limits, overflow checks and canonical serialization. Unknown
mandatory versions/profiles, malformed lengths or absent providers fail closed.
Never treat unknown encrypted bytes as plaintext; public preview readers
must never return encrypted records as preview data. No secret in metadata.

## Implementation sequence and validation

- Add explicit native suite selector, strict JSON/CLI parsing and a compatibility
  default preserving existing key-ID behavior. First add IETF ChaCha20-Poly1305
  using OpenSSL EVP and HKDF domain separation. Add a fixture with mixed AES
  and ChaCha records and public presentation assets.
- Add AES-GCM key-size variants; then CCM with distinct EVP initialization and
  length handling. Gate GCM-SIV and OCB on provider availability. Extended
  envelope design precedes XChaCha, AEGIS, Ascon, SIV and layered profiles.
- Keep existing C ABI structure sizes; use additive options/API and canonical
  suite identifiers. All SDKs share one native implementation. Exact integer
  limits and callback ownership remain unchanged.
- Known-answer tests for every enabled suite, empty and maximum-sized inputs,
  wrong keys, bit flips in tags/ciphertext/AAD, algorithm substitution, nonce
  tamper, unknown IDs, absent providers, mixed packages, old-reader rejection,
  sign/verify, compressed data, metadata-only/no-key public preview reads,
  failed-write cleanup and cancellation.
- Benchmark actual CPU time/throughput, RSS, binary sizes, dependencies and
  package overhead. No fabricated speed claims; collect x86_64/ARM64 results
  with and without hardware crypto. No release until same-commit CI passes.

## Sources

- OpenSSL [AES EVP](https://docs.openssl.org/3.0/man7/EVP_CIPHER-AES/) and
  [current AES EVP](https://docs.openssl.org/master/man7/EVP_CIPHER-AES/);
  [EVP initialization and AEAD modes](https://docs.openssl.org/master/man3/EVP_EncryptInit/).
- [RFC 8439](https://www.rfc-editor.org/rfc/rfc8439) (ChaCha20-Poly1305),
  [RFC 8452](https://www.rfc-editor.org/rfc/rfc8452) (GCM-SIV),
  [RFC 5297](https://www.rfc-editor.org/rfc/rfc5297) (SIV),
  [RFC 7253](https://www.rfc-editor.org/rfc/rfc7253) (OCB).
- [libsodium AEAD constructions](https://doc.libsodium.org/secret-key_cryptography/aead),
  [AEGIS-128L](https://doc.libsodium.org/secret-key_cryptography/aead/aegis-128l),
  [AEGIS-256](https://doc.libsodium.org/secret-key_cryptography/aead/aegis-256).
- [NIST SP 800-232](https://csrc.nist.gov/pubs/sp/800/232/final) (Ascon).
- [RFC 9180](https://www.rfc-editor.org/rfc/rfc9180) (HPKE),
  [RFC 5869](https://www.rfc-editor.org/rfc/rfc5869) (HKDF),
  [FIPS 203](https://csrc.nist.gov/pubs/fips/203/final) (ML-KEM),
  [RFC 9106](https://www.rfc-editor.org/rfc/rfc9106) (Argon2).
