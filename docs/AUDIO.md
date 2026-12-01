# Tone audio pipeline

HomeKara 1.0.3 uses decoded PCM -> vocal-cut (optional) -> SoundTouch -> AudioTrack.
ExoPlayer stays at speed/pitch 1.0. The native processor uses SoundTouch 2.4.0,
float samples, cubic interpolation, a 64-tap anti-alias filter and full WSOLA
search. Stereo channels are processed as a pair. Each tone step is one semitone.

The app sends only the latest requested tone to the playback thread. The engine
ramps by one semitone per 50 ms, without flushing or recreating the DSP on key
presses. Initial tone 0 is a bit-exact PCM bypass. After any shift the DSP remains
in the path, even on returning to 0, so its pending audio is preserved. Seeking,
changing format and starting a new song reset the pipeline, not the requested
tone. Only end-of-stream flushes the time-stretcher.

Input and output frames are counted; output cannot run ahead of input. The
processor drains all final buffers, keeps incomplete input frames between calls,
and prevents the final duration from growing after tone changes. SoundTouch adds
buffering and can have local timing variation of tens of milliseconds; exact
end-to-end duration does not guarantee sample-exact transient alignment.

## Validation

Run `python tools/test-tone.py` for host DSP tests. CI also runs JVM AudioProcessor
contract tests, builds all four Android ABIs, and verifies APK v1 signing for API
19. NDK 25.2.9519653 is pinned because API 19 support was removed in newer NDKs.

Before release, listen on the VNPT SmartBox 2 with the actual HDMI/amplifier path:

- Compare the same bass, percussion, piano and full backing tracks at 0, +/-1,
  +/-3 and +/-6 semitones. Large shifts inherently change instrument timbre.
- Repeatedly press tone up/down, including crossing 0; check for clicks, audible
  gaps and underruns. The upstream anti-alias filter stays enabled; crossover
  artifacts remain a listening-test concern, not a guaranteed solved condition.
- Check lyric/video sync at start, after seeks, after repeated tone changes and
  near the end of a 10-minute song. Verify pause/resume and the next song.
- Check CPU and `AudioTrack` underruns while playing 720p. Host tests do not
  predict ARMv7 real-time performance. If needed, benchmark an integer profile
  separately instead of silently enabling lower-quality quick seek.

This is a music-oriented engine upgrade, not a guarantee that every source track
or a six-semitone shift will be artifact-free. SoundTouch does not preserve vocal
formants. Source, upstream commit and license are in
`app/src/main/cpp/third_party/soundtouch/`.
