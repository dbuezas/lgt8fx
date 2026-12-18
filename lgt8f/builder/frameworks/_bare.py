# Copyright 2014-present PlatformIO <contact@platformio.org>
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

#
# Default flags for bare-metal programming (without any framework layers)
#

from os.path import join

from SCons.Script import Import

Import("env")

board = env.BoardConfig()
platform_dir = env.PioPlatform().get_dir()

machine_flags = [
    "-mmcu=$BOARD_MCU",
]

env.Append(
    ASFLAGS=machine_flags,
    ASPPFLAGS=[
        "-x", "assembler-with-cpp",
    ],

    CFLAGS=[
        "-std=gnu11",
        "-fno-fat-lto-objects"
    ],

    CCFLAGS=machine_flags + [
        "-Os",  # optimize for size
        "-Wall",  # show warnings
        "-ffunction-sections",  # place each function in its own section
        "-fdata-sections",
        "-flto",
    ],

    CXXFLAGS=[
        "-Wno-error=narrowing",
        "-fno-exceptions",
        "-fno-threadsafe-statics",
        "-fpermissive",
        "-std=gnu++11"
    ],

    CPPDEFINES=[
        ("F_CPU", "$BOARD_F_CPU")
    ],

    LINKFLAGS=machine_flags + [
        "-Os",
        "-Wl,--gc-sections",
        "-flto",
        "-fuse-linker-plugin"
    ],

    LIBS=["m"]
)

# The LGT registers (PMX0, DACON, E2PROM, ...) and the chip defines (__LGT8F__,
# __LGT8FX8P__, ...) come from the board's variant header, the same one the
# Arduino build uses: include it in every C and C++ file, after <avr/io.h>,
# which it needs. Not in .S files: it has C declarations.
variant_dir = join(platform_dir, "variants", board.get("build.variant"))
lgt_includes = ["-include", "avr/io.h", "-include", join(variant_dir, "pins_arduino.h")]
env.Append(
    CPPPATH=[join(platform_dir, "cores", board.get("build.core"))],
    CFLAGS=lgt_includes,
    CXXFLAGS=lgt_includes,
)
