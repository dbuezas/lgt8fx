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
# PlatformIO build script for the LGT8Fx core: compile, link, .hex, size and
# upload with avrdude. Based on platformio/platform-atmelavr (Apache-2.0).

from os.path import join

from SCons.Script import ARGUMENTS, AlwaysBuild, Builder, Default, DefaultEnvironment

env = DefaultEnvironment()

env.Replace(
    AR="avr-gcc-ar",
    AS="avr-as",
    CC="avr-gcc",
    CXX="avr-g++",
    GDB="avr-gdb",
    OBJCOPY="avr-objcopy",
    RANLIB="avr-gcc-ranlib",
    SIZETOOL="avr-size",
    ARFLAGS=["rc"],
    # the same sections as recipe.size.regex in platform.txt
    SIZEPROGREGEXP=r"^(?:\.text|\.data|\.bootloader)\s+(\d+).*",
    SIZEDATAREGEXP=r"^(?:\.data|\.bss|\.noinit)\s+(\d+).*",
    SIZECHECKCMD="$SIZETOOL -A -d $SOURCES",
    SIZEPRINTCMD="$SIZETOOL --mcu=$BOARD_MCU -C -d $SOURCES",
    PROGSUFFIX=".elf",
    PROGNAME="firmware",
)

if not env.get("PIOFRAMEWORK"):
    env.SConscript("frameworks/_bare.py", exports="env")

env.Append(
    BUILDERS=dict(
        ElfToHex=Builder(
            action=env.VerboseAction(
                "$OBJCOPY -O ihex -R .eeprom $SOURCES $TARGET", "Building $TARGET"
            ),
            suffix=".hex",
        )
    )
)

target_elf = env.BuildProgram()
target_hex = env.ElfToHex(join("$BUILD_DIR", "${PROGNAME}"), target_elf)
env.Depends(target_hex, "checkprogsize")
target_buildprog = env.Alias("buildprog", target_hex, target_hex)

target_size = env.AddPlatformTarget(
    "size",
    target_elf,
    env.VerboseAction("$SIZEPRINTCMD", "Calculating size $SOURCE"),
    "Program Size",
    "Calculate program size",
)


def before_upload(target, source, env):  # pylint: disable=unused-argument
    env.AutodetectUploadPort()
    env.Append(UPLOADERFLAGS=["-P", "$UPLOAD_PORT"])
    env.FlushSerialBuffer("$UPLOAD_PORT")


if env.subst("$UPLOAD_PROTOCOL") == "custom":
    upload_actions = [env.VerboseAction("$UPLOADCMD", "Uploading $SOURCE")]
else:
    # The same commands as tools.avrdude.upload/program.pattern in platform.txt.
    env.Replace(
        UPLOADER="avrdude",
        UPLOADERFLAGS=[
            "-C",
            join(env.PioPlatform().get_package_dir("tool-avrdude") or "", "avrdude.conf"),
            "-p",
            "$BOARD_MCU",
            "-c",
            "$UPLOAD_PROTOCOL",
            "-b",
            "$UPLOAD_SPEED",
        ],
        UPLOADCMD="$UPLOADER $UPLOADERFLAGS -U flash:w:$SOURCES:i",
    )
    # -D (no chip erase) only through the bootloader, as in platform.txt: a
    # programmer (upload_protocol = stk500v1) erases the chip first.
    if env.subst("$UPLOAD_PROTOCOL") == "arduino":
        env.Append(UPLOADERFLAGS=["-D"])
    if int(ARGUMENTS.get("PIOVERBOSE", 0)):
        env.Prepend(UPLOADERFLAGS=["-v"])
    upload_actions = [
        env.VerboseAction(before_upload, "Looking for upload port..."),
        env.VerboseAction("$UPLOADCMD", "Uploading $SOURCE"),
    ]

env.AddPlatformTarget("upload", target_hex, upload_actions, "Upload")

Default([target_buildprog, target_size])
