package vn.homekara.box.player

import androidx.media3.common.C
import androidx.media3.common.audio.AudioProcessor
import org.junit.Assert.*
import org.junit.Test
import java.nio.ByteBuffer

class SoundTouchAudioProcessorTest {
    private val format = AudioProcessor.AudioFormat(48000, 2, C.ENCODING_PCM_16BIT)

    @Test fun endOfStreamDrainsEveryBlockBeforeReportingEnded() {
        val native = BufferedNative()
        val p = SoundTouchAudioProcessor(native)
        p.configure(format)
        p.flush()
        val input = ByteBuffer.allocate(100_000)
        while (input.hasRemaining()) {
            p.queueInput(input)
            assertFalse(p.getOutput().hasRemaining())
        }
        p.queueEndOfStream()
        assertFalse(p.isEnded())
        var bytes = 0
        var blocks = 0
        while (!p.isEnded()) {
            val out = p.getOutput()
            bytes += out.remaining()
            out.position(out.limit())
            assertTrue(++blocks < 10)
        }
        assertEquals(100_000, bytes)
        assertTrue(blocks > 1)
        p.reset()
        assertEquals(native.created, native.destroyed)
    }

    @Test fun latestToneIsClampedAndChangesDoNotRecreateEngine() {
        val native = BufferedNative()
        val p = SoundTouchAudioProcessor(native)
        p.configure(format)
        p.flush()
        assertTrue(p.isActive)
        p.semitones = 2
        p.semitones = -30
        p.queueInput(ByteBuffer.allocateDirect(4))
        assertEquals(listOf(-6), native.tones)
        p.semitones = 0
        p.queueInput(ByteBuffer.allocateDirect(4))
        assertEquals(listOf(-6, 0), native.tones)
        assertEquals(1, native.created)
        assertEquals(0, native.destroyed)
        p.reset()
        assertEquals(native.created, native.destroyed)
    }

    @Test fun seekDropsBufferedAudioAndPreservesRequestedTone() {
        val native = BufferedNative()
        val p = SoundTouchAudioProcessor(native)
        p.semitones = 3
        p.configure(format)
        p.flush()
        p.queueInput(ByteBuffer.allocate(100))
        p.flush()
        p.queueEndOfStream()
        assertEquals(0, p.getOutput().remaining())
        assertTrue(p.isEnded())
        assertEquals(3, native.initialTone)
        p.reset()
        assertEquals(native.created, native.destroyed)
    }

    @Test fun rejectsFormatsThatWouldSilentlySkipToneProcessing() {
        val p = SoundTouchAudioProcessor(BufferedNative())
        for (f in listOf(
            AudioProcessor.AudioFormat(48000, 2, C.ENCODING_PCM_FLOAT),
            AudioProcessor.AudioFormat(48000, 6, C.ENCODING_PCM_16BIT),
        )) {
            try {
                p.configure(f)
                fail("Expected unsupported format")
            } catch (_: AudioProcessor.UnhandledAudioFormatException) { }
        }
    }

    private class BufferedNative : ToneNative {
        var created = 0
        var destroyed = 0
        var initialTone = 0
        val tones = mutableListOf<Int>()
        private var buffered = 0
        private var finished = false
        override fun create(rate: Int, channels: Int, tone: Int): Long {
            initialTone = tone
            buffered = 0
            finished = false
            return (++created).toLong()
        }
        override fun destroy(handle: Long) { destroyed++ }
        override fun setTone(handle: Long, tone: Int) { tones.add(tone) }
        override fun put(handle: Long, input: ByteBuffer, offset: Int, size: Int) {
            assertTrue(input.isDirect)
            assertTrue(offset + size <= input.capacity())
            buffered += size / 4
        }
        override fun available(handle: Long): Int = if (finished) buffered else 0
        override fun receive(handle: Long, output: ByteBuffer, frames: Int, channels: Int): Int {
            val count = minOf(frames, buffered)
            repeat(count * channels) { output.putShort(0.toShort()) }
            buffered -= count
            return count
        }
        override fun finish(handle: Long) { finished = true }
    }
}
