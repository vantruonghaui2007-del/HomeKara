package vn.homekara.box.player

import androidx.media3.common.C
import androidx.media3.common.audio.AudioProcessor
import androidx.media3.common.audio.BaseAudioProcessor
import java.nio.ByteBuffer

/** Methods are called only by the playback thread. The UI only writes [semitones]. */
class SoundTouchAudioProcessor internal constructor(
    private val native: ToneNative,
) : BaseAudioProcessor() {
    constructor() : this(NativeSoundTouch())

    @Volatile var semitones: Int = 0
    private var handle = 0L
    private var appliedTone = 0
    private var channels = 0
    private var ended = false

    override fun onConfigure(format: AudioProcessor.AudioFormat): AudioProcessor.AudioFormat {
        if (format.encoding != C.ENCODING_PCM_16BIT || format.channelCount !in 1..2) {
            throw AudioProcessor.UnhandledAudioFormatException(format)
        }
        // Stay active at tone 0 so changing tone never rebuilds the AudioSink.
        return format
    }

    override fun onFlush() {
        closeEngine()
        channels = inputAudioFormat.channelCount
        appliedTone = Tone.clamp(semitones)
        ended = false
        if (channels in 1..2) {
            handle = native.create(inputAudioFormat.sampleRate, channels, appliedTone)
        }
    }

    override fun queueInput(inputBuffer: ByteBuffer) {
        check(handle != 0L && !ended)
        if (!inputBuffer.hasRemaining()) return
        val requestedTone = Tone.clamp(semitones)
        if (requestedTone != appliedTone) {
            native.setTone(handle, requestedTone)
            appliedTone = requestedTone
        }
        // Decoder buffers are direct. Bound each call and drain output between
        // calls, so a large input buffer cannot create an unbounded native FIFO.
        val bytes = minOf(inputBuffer.remaining(), 4096)
        if (inputBuffer.isDirect) {
            native.put(handle, inputBuffer, inputBuffer.position(), bytes)
            inputBuffer.position(inputBuffer.position() + bytes)
        } else {
            // Also accept heap buffers (e.g. offline/instrumentation callers).
            val copy = staging
            copy.clear()
            val oldLimit = inputBuffer.limit()
            inputBuffer.limit(inputBuffer.position() + bytes)
            copy.put(inputBuffer)
            inputBuffer.limit(oldLimit)
            native.put(handle, copy, 0, bytes)
        }
        drainOutput()
    }

    private val staging = ByteBuffer.allocateDirect(4096)

    override fun getOutput(): ByteBuffer {
        val output = super.getOutput()
        if (output.hasRemaining()) return output
        // End-of-stream may leave more than one output block in SoundTouch.
        drainOutput()
        return super.getOutput()
    }

    private fun drainOutput() {
        if (handle == 0L) return
        val frames = minOf(native.available(handle), 8192)
        if (frames == 0) return
        val output = replaceOutputBuffer(frames * channels * 2)
        val count = native.receive(handle, output, frames, channels)
        output.position(0)
        output.limit(count * channels * 2)
    }

    override fun onQueueEndOfStream() {
        if (handle != 0L && !ended) {
            native.finish(handle)
            ended = true
        }
        // getOutput() drains after the current output buffer has been consumed.
    }

    override fun isEnded(): Boolean = super.isEnded() &&
        (handle == 0L || native.available(handle) == 0)

    override fun onReset() {
        closeEngine()
        channels = 0
        ended = false
    }

    private fun closeEngine() {
        if (handle != 0L) {
            native.destroy(handle)
            handle = 0L
        }
    }
}

internal interface ToneNative {
    fun create(rate: Int, channels: Int, tone: Int): Long
    fun destroy(handle: Long)
    fun setTone(handle: Long, tone: Int)
    fun put(handle: Long, input: ByteBuffer, offset: Int, size: Int)
    fun available(handle: Long): Int
    fun receive(handle: Long, output: ByteBuffer, frames: Int, channels: Int): Int
    fun finish(handle: Long)
}

internal class NativeSoundTouch : ToneNative {
    companion object { init { System.loadLibrary("homekara_tone") } }
    external override fun create(rate: Int, channels: Int, tone: Int): Long
    external override fun destroy(handle: Long)
    external override fun setTone(handle: Long, tone: Int)
    external override fun put(handle: Long, input: ByteBuffer, offset: Int, size: Int)
    external override fun available(handle: Long): Int
    external override fun receive(handle: Long, output: ByteBuffer, frames: Int, channels: Int): Int
    external override fun finish(handle: Long)
}
