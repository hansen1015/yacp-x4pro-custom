"""Compile two proven X4 Pro hot spots for speed; everything else stays at -Os.

The settings come from running the real code on Espressif's ESP32-S3 emulator and
modelling the chip's 16 KB instruction cache. Instructions, compared with the SDK's
-Os -fno-jump-tables:

    letter drawing (GlyphBitmap.h)   -O2 +11%   -O3 -15%   -> -O3
    chapter XML parser (expat)       -O2 with jump tables -25%   -> used
    FreeType glyph rendering         -O2  +9%, slightly more cache misses -> stays -Os
    unzip (miniz)                    -O2 +10%, -O3  +5%   -> stays -Os

So do not widen this list, or switch the whole firmware to -O2, without measuring.
Instruction counts are not times: only the device's log shows the real effect.
"""
# Path fragment (lower case) -> flags. GCC uses the last -O and -f setting, so these
# override the SDK's. The SDK disables jump tables for code that must run while flash
# is unavailable; expat never does.
SPEED_FLAGS = {
    "/lib/gfxrenderer/gfxrenderer.cpp": ["-O3"],
    "/lib/expat/": ["-O2", "-fjump-tables", "-ftree-switch-conversion"],
}


def flags_for(path):
    path = str(path).replace("\\", "/").lower()
    if path.endswith((".c", ".cpp")):
        for fragment, flags in SPEED_FLAGS.items():
            if fragment in path:
                return flags
    return None


def install(env):
    from SCons.Node.FS import File

    def compile_for_speed(build_env, node):
        if not isinstance(node, File):  # another hook already built this file
            return node
        path = node.srcnode().get_abspath()
        flags = flags_for(path)
        if not flags:
            return node
        print(f"Speed flags {' '.join(flags)}: {path}")
        speed_env = build_env.Clone()
        speed_env.Append(CCFLAGS=flags)
        return speed_env.Object(node)

    env.AddBuildMiddleware(compile_for_speed)


try:
    Import("env")  # noqa: F821 -- provided by PlatformIO
except NameError:
    pass
else:
    install(env)  # noqa: F821
