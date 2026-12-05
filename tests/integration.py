# SPDX-FileCopyrightText: 2026 Cavanshirpro
# SPDX-License-Identifier: LGPL-3.0-only

"""Exercise the actual executable and Python binding against the same core."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "bindings/python"))
from ylplugin import Library, Error, PresentationLimits

CLI, NATIVE = sys.argv[1:3]
checks = 0


def run(*args, expected=0):
    global checks
    result = subprocess.run([CLI, *map(str, args)], text=True, encoding="utf-8", capture_output=True)
    assert result.returncode == expected, (args, result.returncode, result.stdout, result.stderr)
    checks += 1
    return result


def rejected(fn, code):
    global checks
    try:
        fn()
    except Error as error:
        assert error.code == code, (error.code, str(error))
        checks += 1
    else:
        raise AssertionError("operation should have failed")


with tempfile.TemporaryDirectory(prefix="ylplugin-integration-") as temporary:
    work = Path(temporary).resolve()
    library = Library(NATIVE)
    manifest = (ROOT / "examples/plugin.ylspec").read_text()
    fixture = ROOT / "examples/artifacts/game.rcc"
    assert fixture.read_bytes().startswith(b"qres"), "real RCC artifact required"
    run("--version")
    capabilities=json.loads(run("encryption-suites","--json").stdout)
    assert capabilities == library.encryption_suites() and len(capabilities)==16
    run("--help")
    output = work / "converted.ylplugin"
    run("convert", fixture, "--manifest", ROOT / "examples/plugin.ylspec", "--output", output, "--json")
    run("validate", output, "--json")
    discovery = json.loads(run("metadata", output, "--json").stdout)
    assert discovery["scope"] == "metadata-only" and discovery["integrity_status"] == "UNVERIFIED"
    assert run("metadata", output).stdout == library.read_metadata(output)
    unicode_file = work / "Cavanşir-🦁.ylplugin"
    unicode_file.write_bytes(output.read_bytes())
    assert json.loads(run("metadata", unicode_file, "--json").stdout)["metadata"] == library.read_metadata(output)
    run("validate", unicode_file, "--json")
    inspection = json.loads(run("inspect", output, "--json").stdout)
    assert inspection["signed"] is False and inspection["profile_status"] == "VALID"
    assert json.loads(run("list", output, "--json").stdout)[0]["path"] == "game.rcc"
    run("check", output, "--host", ROOT / "examples/host.json", "--json")
    run("check", output, "--host", ROOT / "examples/host.json", "--target", "leominigames", "--json", expected=4)
    with library.open(output) as package:
        package.validate()
        assert package.read("game.rcc") == fixture.read_bytes()
        assert package.read_slice("game.rcc", 0, 4) == b"qres"
        assert len(package.targets) == 3 and len(package.entrypoints) == 2
        host = json.loads((ROOT / "examples/host.json").read_text())
        assert package.check(host)["status"] == "SUPPORTED"
        rejected(lambda: package.read("game.rcc", cancel=lambda: True), 10)
        if os.name != "nt":
            package.extract(work / "python-extracted")
            assert (work / "python-extracted/game.rcc").read_bytes() == fixture.read_bytes()
    if os.name != "nt":
        run("extract", output, "--output", work / "cli-extracted", "--json")
        run("extract", output, "--output", work / "cli-extracted", "--json", expected=3)
    key = os.urandom(32)
    key_path = work / "content.key"
    key_path.write_bytes(key)
    encrypted = work / "encrypted.ylplugin"
    run("encrypt", output, "--output", encrypted, "--key-id", "license", "--key-file", key_path, "--json")
    run("validate", encrypted, "--json", expected=6)
    chacha = work / "chacha.ylplugin"
    run("encrypt", output, "--output", chacha, "--key-id", "license", "--key-file", key_path, "--encryption", "chacha20-poly1305")
    assert library.read_metadata(chacha) == library.read_metadata(encrypted)
    with library.open(chacha) as package:
        assert package.inspect()["resources"][0]["encryption"] == 2
        assert package.read("game.rcc", keys=lambda _: key) == fixture.read_bytes()
    mixed = work / "mixed.ylplugin"
    library.create(mixed, manifest, [
        {"path":"game.rcc","file":str(fixture),"media":"application/x-qt-resource","key_id":"license","encryption":"chacha20-poly1305"},
        {"path":"extra.rcc","file":str(fixture),"media":"application/x-qt-resource","key_id":"license","encryption":"aes-256-gcm"}], keys=lambda _: key)
    with library.open(mixed) as package:
        assert {r["encryption"] for r in package.inspect()["resources"]} == {1,2}
        package.validate(keys=lambda _: key)

    for suite in capabilities:
        if not suite["id"] or not suite["available"]:
            continue
        destination=work/("cipher-"+str(suite["id"]))
        run("encrypt",output,"--output",destination,"--key-id","license","--key-file",key_path,"--encryption",suite["name"])
        assert library.read_metadata(destination)==library.read_metadata(output)
        with library.open(destination) as package:
            assert package.inspect()["resources"][0]["encryption"]==suite["id"]
            assert package.read("game.rcc",keys=lambda _:key)==fixture.read_bytes()
            rejected(lambda:package.read("game.rcc",keys=lambda _:bytes(x^1 for x in key)),6)
    run("validate", encrypted, "--key-id", "license", "--key-file", key_path, "--json")
    with library.open(encrypted) as package:
        assert package.metadata and package.inspect()["profile_status"] == "VALID"
        rejected(lambda: package.read("game.rcc", keys=lambda _: b"x" * 32), 6)
        package.validate(keys=lambda name: key if name == "license" else None)
        assert package.read("game.rcc", keys=lambda _: key) == fixture.read_bytes()
        assert package.check(host)["status"] == "NEEDS_LICENSE"
        assert package.check(host, keys=lambda _: key)["status"] == "SUPPORTED"
    private, public = work / "private.pem", work / "public.pem"
    subprocess.run(["openssl", "genpkey", "-algorithm", "ED25519", "-out", str(private)], check=True, capture_output=True)
    subprocess.run(["openssl", "pkey", "-in", str(private), "-pubout", "-out", str(public)], check=True, capture_output=True)
    signed = work / "signed.ylplugin"
    run("sign", encrypted, "--output", signed, "--key-id", "publisher", "--private-key", private, "--json")
    run("verify", signed, "--key-id", "publisher", "--public-key", public, "--json")
    run("verify", signed, "--key-id", "revoked", "--public-key", public, "--json", expected=5)
    run("encrypt", signed, "--output", work / "drop", "--key-id", "license", "--key-file", key_path, "--json", expected=3)
    # DER SubjectPublicKeyInfo's last 32 bytes are the Ed25519 raw public key.
    der = subprocess.run(["openssl", "pkey", "-pubin", "-in", str(public), "-outform", "DER"], check=True, capture_output=True).stdout
    with library.open(signed) as package:
        package.verify(lambda name: der[-32:] if name == "publisher" else None)
        rejected(lambda: package.verify(lambda _: None), 7)
    python_output = work / "python-built.ylplugin"
    library.create(python_output, manifest, [{"path": "game.rcc", "file": str(fixture), "media": "application/x-qt-resource"}])
    assert python_output.read_bytes() == output.read_bytes()
    # The native parser is shared by CLI and bindings. Reject truncation,
    # wraparound, incorrect types and unknown resource fields before output.
    valid_row = {"path": "game.rcc", "file": str(fixture), "media": "application/x-qt-resource"}
    plan_path = work / "strict-plan.json"
    for field, value in [("alignment", 2**32+8), ("alignment", 8.5),
                         ("alignment", True), ("alignment", -1),
                         ("compression", 0.5), ("compression", 2**32),
                         ("extraction", -1), ("extraction", "1"),
                         ("unknown_field", 1), ("file", 3)]:
        row = dict(valid_row, **{field: value})
        plan_path.write_text(json.dumps({"resources": [row]}))
        bad_output = work / "invalid-plan-output"
        run("create", "--plan", plan_path, "--manifest", ROOT / "examples/plugin.ylspec",
            "--output", bad_output, expected=3)
        rejected(lambda: library.create(bad_output, manifest, [row]), 3)
        assert not bad_output.exists()
    plan_path.write_text(json.dumps({"resources": [valid_row]}))
    run("create", "--plan", plan_path, "--manifest", ROOT / "examples/plugin.ylspec",
        "--output", work / "strict-plan-valid")
    assert (work / "strict-plan-valid").read_bytes() == output.read_bytes()
    library.sign(python_output, work / "python-signed", "publisher", private.read_bytes())
    run("verify", work / "python-signed", "--key-id", "publisher", "--public-key", public, "--json")
    resources = work / "resources"
    resources.mkdir()
    (resources / "game.rcc").write_bytes(fixture.read_bytes())
    run("create", "--root", resources, "--manifest", ROOT / "examples/plugin.ylspec", "--output", work / "root-built", "--compression", "zstd", "--json")
    assert (work / "root-built").read_bytes() == output.read_bytes(), "RCC must not be double-compressed"
    # Presentation discovery: no implicit body reads, no TOC/signature access.
    project = work / "project"
    project.mkdir()
    readme = b"# Plugin overview\n"
    (project / "README.md").write_bytes(readme)
    (project / "LICENSE").write_bytes(b"Test license")
    (project / "COPYING").write_bytes(b"Test companion")
    (project / "SECURITY.md").write_bytes(b"")
    (project / "icon.png").write_bytes(bytes.fromhex("89504e470d0a1a0a"))
    presented = work / "presented.ylplugin"
    create_args = ["create", "--root", resources, "--manifest", ROOT / "examples/plugin.ylspec",
                   "--project-root", project, "--compression", "zstd"]
    run(*create_args, "--output", presented)
    run(*create_args, "--output", work / "presented-again")
    assert presented.read_bytes() == (work / "presented-again").read_bytes()
    report = json.loads(run("presentation", presented, "--json").stdout)
    assert report["integrity_status"] == "UNVERIFIED"
    catalog = report["catalog"]
    assert set(catalog["primary"]) == {"readme", "license", "security", "icon"}
    assert len(catalog["assets"]) == 5
    run("presentation-check", presented)
    run("asset", presented, "--asset", "readme", "--output", work / "preview.md")
    assert (work / "preview.md").read_bytes() == readme
    run("asset", presented, "--asset", "readme", "--output", work / "preview.md", expected=7)
    with library.presentation(presented) as preview:
        assert preview.catalog == report
        assert preview.read("readme") == readme
        assert preview.read("security") == b""
        rejected(lambda: preview.read("missing"), 3)
        rejected(lambda: preview.read("security", cancel=lambda: True), 10)
    with library.open(presented) as package:
        package.check_presentation_toc()
        package.validate()
    rejected(lambda: library.presentation(presented, presentation_limits=PresentationLimits(text=1)), 4)
    with library.presentation(output) as legacy:
        assert legacy.catalog["catalog"] is None
    example = ROOT / "examples/presentation/frontpage.py"
    example_env = dict(os.environ, PYTHONPATH=str(ROOT / "bindings/python"))
    def frontpage(*args):
        result = subprocess.run([sys.executable, str(example), str(presented), "--library", NATIVE, *map(str,args)],
                                capture_output=True, text=True, encoding="utf-8", env=example_env)
        assert result.returncode == 0, result.stderr
        return result.stdout
    listing = frontpage()
    assert "readme:" in listing and "# Plugin overview" not in listing
    assert "# Plugin overview" in frontpage("--view", "readme")
    frontpage("--view", "icon", "--icon-output", work / "frontpage-icon.png")
    assert (work / "frontpage-icon.png").read_bytes() == (project / "icon.png").read_bytes()
    raw = bytearray(presented.read_bytes())
    frame_end = 128 + int.from_bytes(raw[40:48], "little")
    asset = next(a for a in catalog["assets"] if a["id"] == "readme")
    asset_start, asset_end = asset["offset"], asset["offset"] + asset["length"]
    # Extend the declared payload to a virtual 5 GiB. No unrelated bytes exist
    # in the reader, so any accidental read outside metadata/selected asset fails.
    virtual_size = 5 * 1024**3
    payload_start = int.from_bytes(raw[72:80], "little")
    virtual = bytearray(raw)
    virtual[24:32] = virtual_size.to_bytes(8, "little")
    virtual[80:88] = (virtual_size - payload_start).to_bytes(8, "little")
    requests = []
    def reader(offset, count):
        assert offset + count <= frame_end or asset_start <= offset <= asset_end and offset + count <= asset_end
        requests.append((offset, count))
        return bytes(virtual[offset:offset+count])
    with library.presentation_reader(virtual_size, reader) as preview:
        assert preview.catalog == report
        assert sum(n for _, n in requests) == frame_end
        assert preview.read("readme") == readme
        assert sum(n for _, n in requests) == frame_end + len(readme)
    raw[asset_start] ^= 1
    tampered = work / "tampered-preview"
    tampered.write_bytes(raw)
    with library.presentation(tampered) as preview:
        rejected(lambda: preview.read("readme"), 6)
    raw = bytearray(presented.read_bytes())
    raw[int.from_bytes(raw[48:56], "little")] ^= 128
    bad_index = work / "bad-preview-toc"
    bad_index.write_bytes(raw)
    with library.presentation(bad_index) as preview:
        assert preview.read("readme") == readme
    run("presentation-check", bad_index, expected=3)
    # Keep the TOC structurally valid and its payload hash unchanged, but
    # disagree with the catalog's media type. Full validation must reject it.
    mismatch = bytearray(presented.read_bytes())
    toc_start = int.from_bytes(mismatch[48:56], "little")
    toc_end = toc_start + int.from_bytes(mismatch[56:64], "little")
    media = mismatch.index(b"text/markdown", toc_start, toc_end)
    mismatch[media] = ord("x")
    bad_catalog = work / "catalog-toc-mismatch"
    bad_catalog.write_bytes(mismatch)
    run("presentation-check", bad_catalog, expected=5)
    run("validate", bad_catalog, expected=5)
    with library.open(bad_catalog) as package:
        assert package.read(asset["resource"]) == readme
        rejected(lambda: package.validate(), 6)
    # A known namespace with an unknown version is not fully validated.
    unknown = bytearray(presented.read_bytes())
    namespace = unknown.index(b"xyz.younglion.ylplugin.presentation", 128, frame_end)
    version = unknown.index(b"1.0", namespace, frame_end)
    unknown[version] = ord("9")
    future = work / "future-catalog"
    future.write_bytes(unknown)
    run("metadata", future)
    run("validate", future, expected=9)
    presented_encrypted = work / "presented-encrypted"
    run("encrypt", presented, "--output", presented_encrypted, "--key-id", "license", "--key-file", key_path)
    presented_chacha = work / "presented-chacha"
    run("encrypt", presented, "--output", presented_chacha, "--key-id", "license", "--key-file", key_path, "--encryption", "chacha20-poly1305")
    with library.presentation(presented_chacha) as preview:
        assert preview.read("readme") == readme
    with library.open(presented_chacha) as package:
        assert any(r["encryption"] == 2 for r in package.inspect()["resources"])
        package.check_presentation_toc()
        package.validate(keys=lambda _: key)
    with library.presentation(presented_encrypted) as preview:
        assert preview.read("readme") == readme
    with library.open(presented_encrypted) as package:
        package.check_presentation_toc()
        package.validate(keys=lambda _: key)
        assert package.read("game.rcc", keys=lambda _: key) == fixture.read_bytes()
    presented_signed = work / "presented-signed"
    run("sign", presented_encrypted, "--output", presented_signed, "--key-id", "publisher", "--private-key", private)
    run("verify", presented_signed, "--key-id", "publisher", "--public-key", public)
    with library.presentation(presented_signed) as preview:
        assert preview.read("readme") == readme
    overrides = work / "roles.json"
    overrides.write_text(json.dumps({"icon": None, "readme": "SECURITY.md", "security": None}))
    run(*create_args, "--presentation-plan", overrides, "--output", work / "overridden")
    with library.presentation(work / "overridden") as preview:
        assert preview.read("readme") == b""
        assert "icon" not in preview.catalog["catalog"]["primary"]
    run(*create_args, "--no-presentation", "--output", work / "disabled")
    with library.presentation(work / "disabled") as preview:
        assert preview.catalog["catalog"] is None
    (project / "unicode-\u015f.md").write_bytes(readme)
    overrides.write_text(json.dumps({"readme": {"source": "unicode-\u015f.md", "resource": "docs/custom.md"}}))
    run(*create_args, "--presentation-plan", overrides, "--output", work / "mapped")
    with library.presentation(work / "mapped") as preview:
        assert preview.read("readme") == readme
        assert next(a for a in preview.catalog["catalog"]["assets"] if a["id"] == "readme")["resource"] == "docs/custom.md"
    (project / "README.md").write_bytes(b"\xff")
    run(*create_args, "--output", work / "invalid-text", expected=3)
    (project / "README.md").write_bytes(readme)
    (project / "icon.png").write_bytes(b"not an icon")
    run(*create_args, "--output", work / "invalid-icon", expected=3)
    (project / "icon.png").write_bytes(bytes.fromhex("89504e470d0a1a0a"))
    overrides.write_text(json.dumps({"readme": "missing.md"}))
    run(*create_args, "--presentation-plan", overrides, "--output", work / "missing-preview", expected=7)
    # Mixed resource alignments and repacking of an existing catalog.
    rebuilt = work / "rebuilt-preview"
    with library.open(presented) as package:
        rows = package.inspect()["resources"]
        plan = []
        for i, row in enumerate(rows):
            path = work / ("snapshot-" + str(i))
            path.write_bytes(package.read(row["path"]))
            plan.append({"path": row["path"], "file": str(path), "media": row["media"],
                         "alignment": 4096 if i == 0 else 64})
        library.create(rebuilt, package.metadata, plan)
    with library.presentation(rebuilt) as preview:
        assert preview.read("readme") == readme
    with library.open(rebuilt) as package:
        package.check_presentation_toc()
    corrupt = work / "truncated"
    corrupt.write_bytes(output.read_bytes()[:127])
    assert json.loads(run("inspect", corrupt, "--json", expected=3).stderr)["code"] == 1
    run("nonsense", output, "--json", expected=9)
    run("create", "--nonsense", "bad", "--json", expected=3)
    assert not list(work.glob(".ylplugin-*")), "no staging leaks"
print(f"{checks} CLI/Python checks passed")
