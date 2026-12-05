# Ascon-AEAD128 reference implementation

Unmodified files from [ascon/ascon-c](https://github.com/ascon/ascon-c) commit
`446347f21b209f3921c65ece70027c366cbe1693`, `crypto_aead/asconaead128/ref` and
`tests/crypto_aead.h`. Licensed CC0-1.0 (LICENSE). Build definitions rename the
two generic SUPERCOP API symbols to avoid collisions; debug state printing
is not enabled. This is the NIST SP 800-232 variant, not legacy Ascon-128a.
The reference implementation is not an independent side-channel audit.
