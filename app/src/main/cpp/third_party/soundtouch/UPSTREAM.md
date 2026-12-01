# SoundTouch 2.4.0

Copyright Olli Parviainen, 2001–2025. LGPL-2.1-or-later; see COPYING.TXT.

Upstream: https://codeberg.org/soundtouch/soundtouch
Source mirror: https://github.com/silvansky/soundtouch
Pinned source commit: b8e2a5f3f04483691962ab1a36ffa166abdcd675

The library headers and source/SoundTouch sources are vendored for reproducible,
offline native builds. BPMDetect/PeakFinder are retained as source but not linked.
HomeKara links libsoundtouch.so separately; license text is also bundled in assets.

Local change: STTypes.h accepts HOMEKARA_FLOAT_AUDIO to keep float samples on
ARMv7 Android's softfp ABI. The ABI describes argument passing and does not mean
the processor lacks hardware floating point. This avoids an implicit switch to
integer samples that would disagree with the JNI engine's float buffers.

No fast-math, quick-seek, or anti-alias-disable crossover mode is enabled.

