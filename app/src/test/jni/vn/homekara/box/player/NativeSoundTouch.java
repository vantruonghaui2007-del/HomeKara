package vn.homekara.box.player;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/** Host smoke test for the exact JNI signatures used by Kotlin. */
public final class NativeSoundTouch {
    static { System.loadLibrary("homekara_tone"); }
    native long create(int rate, int channels, int tone);
    native void destroy(long handle);
    native void setTone(long handle, int tone);
    native void put(long handle, ByteBuffer input, int offset, int size);
    native int available(long handle);
    native int receive(long handle, ByteBuffer output, int frames, int channels);
    native void finish(long handle);

    public static void main(String[] args) {
        NativeSoundTouch api = new NativeSoundTouch();
        for (int tone : new int[] {0, -6, 6}) {
            long h = api.create(48000, 2, tone);
            try {
                ByteBuffer pcm = ByteBuffer.allocateDirect(48000 * 4 + 8).order(ByteOrder.nativeOrder());
                for (int i = 8; i < pcm.capacity(); i += 2) pcm.putShort(i, (short) 0);
                // Non-zero offset, odd chunks and native bounds checking.
                api.put(h, pcm, 8, 1023);
                api.put(h, pcm, 1031, pcm.capacity() - 1031);
                api.setTone(h, 3);
                api.finish(h);
                ByteBuffer output = ByteBuffer.allocateDirect(8192 * 4).order(ByteOrder.nativeOrder());
                int frames = 0;
                while (api.available(h) != 0) {
                    int n = api.receive(h, output, Math.min(8192, api.available(h)), 2);
                    if (n <= 0) throw new AssertionError("JNI drain stalled");
                    for (int i = 0; i < n * 4; i += 2) {
                        if (output.getShort(i) != 0) throw new AssertionError("Silence corrupted");
                    }
                    frames += n;
                }
                if (frames != 48000) throw new AssertionError("JNI duration changed: " + frames);
                try {
                    api.put(h, pcm, -1, 4);
                    throw new AssertionError("Invalid buffer accepted");
                } catch (IllegalStateException expected) { }
            } finally { api.destroy(h); }
        }
        System.out.println("PASS: JNI loading, all method signatures, PCM offsets, EOS, bounds and lifecycle");
    }
}

