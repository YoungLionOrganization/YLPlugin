// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

package xyz.younglion.ylplugin;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Map;
import java.util.List;
import java.util.Arrays;
import java.security.KeyPairGenerator;
import java.util.Base64;
import java.nio.charset.StandardCharsets;

public final class SmokeTest {
    static int checks;
    static void check(boolean value) { checks++; if (!value) throw new AssertionError("Java check " + checks); }
    static void rejected(Runnable operation, int code) {
        try { operation.run(); throw new AssertionError("native operation accepted"); }
        catch (YLPluginException expected) { check(expected.getCode() == code); }
    }
    @SuppressWarnings("unchecked") public static void main(String[] args) throws Exception {
        Path root = Path.of(args[0]), work = Files.createTempDirectory("ylplugin-java-").toRealPath();
        String fixture = root.resolve("examples/artifacts/data.ylplugin").toString();
        String manifest = Files.readString(root.resolve("examples/data/plugin.ylspec"));
        Map<String,Object> resource = Map.of("path", "catalog.json", "file", root.resolve("examples/data/catalog.json").toString(), "media", "application/json");
        Map<String,Object> host = Map.of("id", "xyz.example.data-viewer", "api", "1.0", "os", "linux", "arch", "x86_64", "runtimes", Map.of("data", "1.0"), "memory", 67108864);
        try {
            if (System.getProperty("ylplugin.native.path", "").isEmpty()) check(Cli.run("validate", fixture) == 0);
            check(YLPlugin.encryptionSuites().size()==16);
        check(YLPlugin.encryptionSuites().get(15).get("name").equals("aes-256-gcm+chacha20-poly1305"));
        check(YLPlugin.version().equals(YLPlugin.VERSION));
            try (Plugin p = YLPlugin.open(fixture)) {
                check(YLPlugin.readMetadata(fixture).equals(p.metadata()));
                rejected(() -> YLPlugin.readMetadata(fixture, Map.of("metadata", 1)), 4);
                byte[] broken = Files.readAllBytes(Path.of(fixture));
                int toc = (int)java.nio.ByteBuffer.wrap(broken).order(java.nio.ByteOrder.LITTLE_ENDIAN).getLong(48);
                broken[toc] ^= (byte)128;
                Path corrupt = work.resolve("broken-toc"); Files.write(corrupt, broken);
                check(YLPlugin.readMetadata(corrupt.toString()).equals(p.metadata()));
                rejected(() -> YLPlugin.open(corrupt.toString()), 1);
                p.validate(); check(new String(p.read("catalog.json"), StandardCharsets.UTF_8).contains("42"));
                Map<String,Object> permission = (Map<String,Object>)p.targets().get(1).get("required_permissions");
                check(permission.get("value").equals(Long.MAX_VALUE));
                check(Arrays.equals(p.permissionBytes(0, true), new byte[]{37,8,(byte)255,0}));
                check(p.check(host).get("status").equals("SUPPORTED"));
                check(p.readSlice("catalog.json", 0, 1)[0] == '{');
                rejected(() -> p.read("catalog.json", null, () -> true), 10);
                rejected(() -> p.readSlice("catalog.json", -1, 1), 3);
            }
            YLPlugin.create(work.resolve("roundtrip").toString(), manifest, List.of(resource));
            check(Arrays.equals(Files.readAllBytes(work.resolve("roundtrip")), Files.readAllBytes(Path.of(fixture))));
            for (Map<String,Object> patch : List.<Map<String,Object>>of(
                    Map.of("alignment",4294967304L), Map.of("alignment",8.5), Map.of("alignment",true),
                    Map.of("compression",0.5), Map.of("compression",4294967296L),
                    Map.of("extraction",-1), Map.of("extraction","1"),
                    Map.of("unknown_field",1), Map.of("file",3))) {
                Map<String,Object> invalid = new java.util.HashMap<>(resource);
                invalid.putAll(patch);
                rejected(() -> YLPlugin.create(work.resolve("invalid-plan").toString(), manifest, List.of(invalid)),3);
            }
            Path readme = work.resolve("README.md"); Files.writeString(readme, "# Read me\n");
            String presentationManifest = manifest + "\n[extensions.\"xyz.younglion.ylplugin.presentation\"]\nversion = \"1.0\"\n[[extensions.\"xyz.younglion.ylplugin.presentation\".assets]]\nid = \"readme\"\nrole = \"readme\"\nresource = \"README.md\"\nmedia_type = \"text/markdown\"\nformat = \"markdown\"\nencoding = \"utf-8\"\noffset = 0\nlength = 0\nsha256 = \"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\"\n";
            String preview = work.resolve("presented").toString();
            YLPlugin.create(preview, presentationManifest, List.of(resource,
                Map.of("path","README.md","file",readme.toString(),"media","text/markdown","alignment",4096)));
            check(YLPlugin.presentation(preview).get("integrity_status").equals("UNVERIFIED"));
            check(Arrays.equals(YLPlugin.readPresentationAsset(preview,"readme"),Files.readAllBytes(readme)));
            check(YLPlugin.presentation(fixture).get("catalog") == null);
            try (Presentation handle = YLPlugin.openPresentation(preview)) {
                check(handle.catalog().equals(YLPlugin.presentation(preview)));
                check(Arrays.equals(handle.read("readme"), Files.readAllBytes(readme)));
                rejected(() -> handle.read("readme", () -> true), 10);
            }
            try (Plugin p = YLPlugin.open(preview)) { p.checkPresentationToc(); }
            rejected(() -> YLPlugin.readPresentationAsset(preview,"missing"),3);
            rejected(() -> YLPlugin.presentation(preview,Map.of(),Map.of("text",1),null),4);
            String unicode = manifest.replace("version = \"1.0.0\"", "version = \"1.0.0\"\npublisher = \"Cavanşir 🦁\"");
            YLPlugin.create(work.resolve("unicode").toString(), unicode, List.of(resource));
            try (Plugin p = YLPlugin.open(work.resolve("unicode").toString())) { check(p.metadata().contains("Cavanşir 🦁")); }
            byte[] key = new byte[32]; Arrays.fill(key, (byte)37);
            KeyProvider keys = id -> id.equals("content") ? key : null;
            Map<String,Object> encrypted = Map.of("path", "catalog.json", "file", resource.get("file"), "media", "application/json", "compression", 1, "key_id", "content");
            YLPlugin.create(work.resolve("encrypted").toString(), manifest, List.of(encrypted), keys, null);
            try (Plugin p = YLPlugin.open(work.resolve("encrypted").toString())) {
                rejected(() -> p.read("catalog.json"), 8);
                rejected(() -> p.read("catalog.json", id -> new byte[32], null), 6);
                check(p.read("catalog.json", id -> { rejected(p::close, 3); return key; }, null).length > 0);
                try { p.read("catalog.json", id -> { throw new IllegalStateException("provider failure"); }, null); throw new AssertionError(); }
                catch (IllegalStateException expected) { check(expected.getMessage().equals("provider failure")); }
                p.validate(keys, null);
            }
            java.security.KeyPair pair = KeyPairGenerator.getInstance("Ed25519").generateKeyPair();
            String pem = "-----BEGIN PRIVATE KEY-----\n" + Base64.getMimeEncoder(64, new byte[]{'\n'}).encodeToString(pair.getPrivate().getEncoded()) + "\n-----END PRIVATE KEY-----\n";
            YLPlugin.sign(work.resolve("encrypted").toString(), work.resolve("signed").toString(), "publisher", pem.getBytes(StandardCharsets.US_ASCII));
            byte[] der = pair.getPublic().getEncoded(), pub = Arrays.copyOfRange(der, der.length - 32, der.length);
            try (Plugin p = YLPlugin.open(work.resolve("signed").toString())) { p.verify(id -> pub); rejected(() -> p.verify(id -> null), 7); }
            Plugin closed = YLPlugin.open(fixture); closed.close(); closed.close();
            try { closed.inspect(); throw new AssertionError(); } catch (IllegalStateException expected) { check(true); }
            try (Plugin unknown = YLPlugin.open(root.resolve("tests/vectors/unsupported-profile.ylplugin").toString())) { rejected(unknown::targets, 2); }
            rejected(() -> YLPlugin.open(fixture + "\0bad"), 3);
            System.out.println(checks + " Java/JNI checks passed");
        } finally {
            try (java.util.stream.Stream<Path> files = Files.walk(work)) {
                files.sorted(java.util.Comparator.reverseOrder()).forEach(path -> { try { Files.delete(path); } catch (java.io.IOException error) { throw new java.io.UncheckedIOException(error); } });
            }
        }
    }
}
