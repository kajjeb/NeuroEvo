# PlatformIO post-build script: copy the app image to launcher/<name>-<version>.bin
# so it can go straight onto the SD card for M5Launcher (bmorcelli/Launcher).
#
# Why the plain firmware.bin and not a merged image: Launcher keeps its own
# bootloader and partition table. Given an app-only image, it just writes it
# into a free app slot. A merged image (bootloader + partition table + app)
# would also make Launcher create the data partitions listed in our table
# (spiffs, coredump), which this firmware never uses and which waste flash.
#
# The file name becomes the app's name in Launcher's list (max 20 characters
# before ".bin"), so the version is part of it: you can see which one is installed.
#
# Settings, in the env's section of platformio.ini:
#   extra_scripts = post:tools/launcher_bin.py
#   custom_launcher_name = NeuroEvo-TTT
import os
import re
import shutil

Import("env")  # noqa: F821  (provided by PlatformIO's build system, SCons)


def read_fw_version(src_dir, build_src_filter):
    # FW_VERSION is defined in the firmware's main.cpp; find that folder from the
    # build_src_filter, e.g. "+<cardputer_ttt/>".
    match = re.search(r"\+<([^>/]+)/?>", build_src_filter or "")
    if not match:
        return None
    main_cpp = os.path.join(src_dir, match.group(1), "main.cpp")
    if not os.path.isfile(main_cpp):
        return None
    with open(main_cpp, encoding="utf-8") as f:
        found = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', f.read())
    return found.group(1) if found else None


def copy_for_launcher(source, target, env):
    firmware = target[0].get_abspath()
    name = env.GetProjectOption("custom_launcher_name", env["PIOENV"])
    filt = env.GetProjectOption("build_src_filter", "")
    if isinstance(filt, list):
        filt = " ".join(filt)
    version = read_fw_version(env.subst("$PROJECT_SRC_DIR"), filt)
    base = f"{name}-{version}" if version else name
    if len(base) > 20:
        print(f"[launcher] note: Launcher shows only the first 20 characters of '{base}'")
    out_dir = os.path.join(env.subst("$PROJECT_DIR"), "launcher")
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, base + ".bin")
    shutil.copyfile(firmware, out)
    size_kb = os.path.getsize(out) / 1024
    print(f"[launcher] SD card file ready: {out} ({size_kb:.0f} KB)")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", copy_for_launcher)  # noqa: F821
