// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

package xyz.younglion.ylplugin;
import java.lang.ref.Cleaner;
import java.lang.ref.Reference;
import java.util.Map;

/** Native metadata-only discovery handle. Hash verification is not publisher authentication. */
public final class Presentation implements AutoCloseable {
    private static final Cleaner CLEANER = Cleaner.create();
    private static final class State implements Runnable {
        private long handle;
        State(long handle) { this.handle = handle; }
        synchronized Object call(String op, Map<String, ?> args, Cancellation cancel) {
            if (handle == 0) throw new IllegalStateException("presentation is closed");
            return Native.invoke(handle, op, Json.encode(args), null, null, null, cancel);
        }
        public synchronized void run() { if (handle != 0) { Native.close(handle); handle = 0; } }
    }
    private final State state;
    private final Cleaner.Cleanable cleanable;
    Presentation(String path, Map<String, ?> limits, Map<String, ?> presentationLimits) {
        state = new State(Native.open(path, Json.encode(Map.of("presentation", Map.of("limits", limits, "presentationLimits", presentationLimits)))));
        cleanable = CLEANER.register(this, state);
    }
    private Object call(String op, Map<String, ?> args, Cancellation cancel) {
        try { return state.call(op, args, cancel); }
        finally { Reference.reachabilityFence(this); }
    }
    @SuppressWarnings("unchecked")
    public Map<String, Object> catalog() { return (Map<String, Object>)call("presentationCatalog", Map.of(), null); }
    public byte[] read(String id) { return read(id, null); }
    public byte[] read(String id, Cancellation cancel) { return (byte[])call("presentationRead", Map.of("id", id), cancel); }
    public void close() { state.run(); cleanable.clean(); }
}
