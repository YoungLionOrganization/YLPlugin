// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

package xyz.younglion.ylplugin;
import java.util.Map;
import java.util.List;

/** Static native SDK operations; no plugin code is executed by these methods. */
public final class YLPlugin {
    public static final String VERSION = "0.1.5";
    public static String version() { return (String)Native.invoke(0, "version", "{}", null, null, null, null); }
    /** Stable suite IDs and actual native provider availability. */
    @SuppressWarnings("unchecked")
    public static java.util.List<Map<String, Object>> encryptionSuites() {
        return (java.util.List<Map<String, Object>>)Native.invoke(0, "encryptionSuites", "{}", null, null, null, null);
    }
    public static Plugin open(String path) { return new Plugin(path, Map.of()); }
    /** Reads the header and YLSpec frame only, without a Plugin handle or payload scan. */
    public static String readMetadata(String path) { return readMetadata(path, Map.of()); }
    public static String readMetadata(String path, Map<String, ?> limits) {
        return (String)Native.invoke(0, "readMetadata", Json.encode(Map.of("path", path, "limits", limits)), null, null, null, null);
    }
    public static Presentation openPresentation(String path) { return openPresentation(path, Map.of(), Map.of()); }
    public static Presentation openPresentation(String path, Map<String, ?> limits, Map<String, ?> presentationLimits) {
        return new Presentation(path, limits, presentationLimits);
    }
    /** Metadata-only catalog discovery; descriptors are not publisher-authenticated. */
    public static Map<String, Object> presentation(String path) { return presentation(path, Map.of(), Map.of(), null); }
    @SuppressWarnings("unchecked")
    public static Map<String, Object> presentation(String path, Map<String, ?> limits, Map<String, ?> presentationLimits, Cancellation cancel) {
        return (Map<String, Object>)Native.invoke(0, "presentation", Json.encode(Map.of("path", path, "limits", limits, "presentationLimits", presentationLimits)), null, null, null, cancel);
    }
    public static byte[] readPresentationAsset(String path, String id) { return readPresentationAsset(path, id, Map.of(), Map.of(), null); }
    public static byte[] readPresentationAsset(String path, String id, Map<String, ?> limits, Map<String, ?> presentationLimits, Cancellation cancel) {
        return (byte[])Native.invoke(0, "readPresentationAsset", Json.encode(Map.of("path", path, "id", id, "limits", limits, "presentationLimits", presentationLimits)), null, null, null, cancel);
    }
    public static Plugin open(String path, Map<String, ?> limits) { return new Plugin(path, limits); }
    public static void create(String output, String manifest, List<? extends Map<String, ?>> resources) { create(output, manifest, resources, null, null); }
    public static void create(String output, String manifest, List<? extends Map<String, ?>> resources, KeyProvider keys, Cancellation cancel) {
        Native.invoke(0, "create", Json.encode(Map.of("output", output, "manifest", manifest, "resources", resources)), null, keys, null, cancel);
    }
    public static void sign(String input, String output, String keyId, byte[] privatePem) {
        Native.invoke(0, "sign", Json.encode(Map.of("input", input, "output", output, "keyId", keyId)), privatePem, null, null, null);
    }
    private YLPlugin() {}
}
