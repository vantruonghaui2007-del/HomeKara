"""Host DSP regression tests; no Android device or downloaded dependencies required."""
from pathlib import Path
import os
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
cpp = root / "app/src/main/cpp"
vendor = cpp / "third_party/soundtouch"
build = root / "build/tone-tests"
build.mkdir(parents=True, exist_ok=True)
sources = [p for p in (vendor / "source/SoundTouch").glob("*.cpp")
           if p.name not in ("BPMDetect.cpp", "PeakFinder.cpp")]
exe = build / ("tone-tests.exe" if os.name == "nt" else "tone-tests")
command = [os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-Wall", "-Wextra",
           "-DSOUNDTOUCH_FLOAT_SAMPLES=1", "-DHOMEKARA_FLOAT_AUDIO=1",
           "-I" + str(cpp), "-I" + str(vendor / "include"),
           str(cpp / "ToneEngine.cpp"), str(root / "app/src/test/cpp/tone_engine_test.cpp"),
           *map(str, sources), "-o", str(exe)]
if os.name == "nt":
    command.append("-static")
subprocess.run(command, check=True)
subprocess.run([str(exe)], check=True)

# Verify the native bridge as well as the DSP. JAVA_HOME is provided by CI;
# locally it can point to any JDK 17+ without installing an Android SDK.
java_home = os.environ.get("JAVA_HOME")
if not java_home:
    sys.exit("JAVA_HOME must point to a JDK to run the JNI verification")
jdk = Path(java_home)
platform = "win32" if os.name == "nt" else ("darwin" if sys.platform == "darwin" else "linux")
libname = "homekara_tone.dll" if os.name == "nt" else ("libhomekara_tone.dylib" if sys.platform == "darwin" else "libhomekara_tone.so")
bridge = [os.environ.get("CXX", "g++"), "-std=c++17", "-O2", "-shared",
          "-DSOUNDTOUCH_FLOAT_SAMPLES=1", "-DHOMEKARA_FLOAT_AUDIO=1",
          "-I" + str(cpp), "-I" + str(vendor / "include"),
          "-I" + str(jdk / "include"), "-I" + str(jdk / "include" / platform),
          str(cpp / "ToneEngine.cpp"), str(cpp / "tone_jni.cpp"),
          *map(str, sources), "-o", str(build / libname)]
bridge += ["-static"] if os.name == "nt" else ["-fPIC"]
subprocess.run(bridge, check=True)
subprocess.run([str(jdk / "bin/javac"), "-d", str(build),
                str(root / "app/src/test/jni/vn/homekara/box/player/NativeSoundTouch.java")], check=True)
subprocess.run([str(jdk / "bin/java"), "-Djava.library.path=" + str(build),
                "-cp", str(build), "vn.homekara.box.player.NativeSoundTouch"], check=True)

