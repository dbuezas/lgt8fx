# PlatformIO "arduino" framework for the LGT8Fx core. The flags follow the
# recipes in ../../platform.txt; keep both in step.
#
# Clock settings (platformio.ini), the same choices as the Arduino IDE menus:
#   board_build.clock_source = 1    ; 1 = internal 32 MHz, 2 = external crystal
#   board_build.f_osc = 16000000L   ; oscillator frequency
#   board_build.f_cpu = 16000000L   ; f_osc / clock divider (1, 2, 4 ... 32)
#   board_build.e2prom_kb = 1       ; emulated E2PROM in KB: 0 (off), 1, 2, 4, 8
#     (2 and up erase the serial bootloader: also set board_upload.maximum_size,
#     28672 / 24576 / 16384, and upload with a programmer)

import sys
from os.path import join

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
board = env.BoardConfig()

# This platform is the core itself: the framework sits next to this script.
FRAMEWORK_DIR = env.PioPlatform().get_dir()


def fail(message):
    sys.stderr.write("Error: %s\n" % message)
    env.Exit(1)


def hz(value):
    return int(str(value).rstrip("Ll"))


clock_source = str(board.get("build.clock_source"))
f_osc = hz(board.get("build.f_osc"))
f_cpu = hz(board.get("build.f_cpu"))
f_div = f_osc // f_cpu if f_cpu else 0

if clock_source not in ("1", "2"):
    fail("board_build.clock_source must be 1 (internal) or 2 (external)")
if clock_source == "1" and f_osc != 32000000:
    fail("the internal oscillator runs at 32 MHz: set board_build.f_osc = 32000000L")
if f_div * f_cpu != f_osc or f_div not in (1, 2, 4, 8, 16, 32):
    fail(
        "board_build.f_cpu (%d) must be board_build.f_osc (%d) divided by 1, 2, 4, 8, 16 or 32"
        % (f_cpu, f_osc)
    )

e2prom_kb = str(board.get("build.e2prom_kb", "1"))
if e2prom_kb not in ("0", "1", "2", "4", "8"):
    fail("board_build.e2prom_kb must be 0, 1, 2, 4 or 8")

machine_flags = ["-mmcu=$BOARD_MCU"]

env.Append(
    CPPDEFINES=[
        ("F_CPU", "%dL" % f_cpu),
        ("F_OSC", "%dL" % f_osc),
        ("F_DIV", f_div),
        ("CLOCK_SOURCE", clock_source),
        ("E2PROM_KB", e2prom_kb),
        ("ARDUINO", 10808),
        "ARDUINO_" + board.get("build.board"),
        "ARDUINO_ARCH_AVR",
    ],
    ASFLAGS=machine_flags,
    ASPPFLAGS=["-x", "assembler-with-cpp", "-flto"],
    CCFLAGS=machine_flags + ["-Os", "-ffunction-sections", "-fdata-sections", "-flto"],
    CFLAGS=["-std=gnu11", "-fno-fat-lto-objects"],
    CXXFLAGS=["-std=gnu++11", "-fpermissive", "-fno-exceptions", "-fno-threadsafe-statics"],
    LINKFLAGS=machine_flags + ["-Os", "-flto", "-fuse-linker-plugin", "-Wl,--gc-sections"],
    LIBS=["m"],
    LIBSOURCE_DIRS=[join(FRAMEWORK_DIR, "libraries")],
)

core_dir = join(FRAMEWORK_DIR, "cores", board.get("build.core"))
variant_dir = join(FRAMEWORK_DIR, "variants", board.get("build.variant"))
env.Append(CPPPATH=[core_dir, variant_dir])

env.Prepend(
    LIBS=[
        env.BuildLibrary(join("$BUILD_DIR", "FrameworkArduinoVariant"), variant_dir),
        env.BuildLibrary(join("$BUILD_DIR", "FrameworkArduino"), core_dir),
    ]
)
