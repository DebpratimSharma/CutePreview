"""Relink only the dock objects from a matching, already built Cutefish tree."""
import concurrent.futures
import pathlib
import shlex
import shutil
import subprocess
import sys

Path = pathlib.Path
fork = Path(sys.argv[1]).resolve()
project = Path(__file__).resolve().parent
out = project / "build"
cmake = fork / "build"
original = fork / "src/src/shell/dock"
overlay = out / "shell/dock"
test = sys.argv[2:] == ["test"]
flags = (cmake / "CMakeFiles/cutefish-shell-dock-view.dir/flags.make").read_text()
includes = shlex.split(next(s.split(" = ", 1)[1] for s in flags.splitlines()
                            if s.startswith("CXX_INCLUDES = ")))
tests = fork / "src/tests"
command = ["c++", "-std=c++20", "-O2", "-pthread", "-DNDEBUG", "-I"+str(out),
           "-I"+str(project/"src"), *includes]
sources = ["dock_tooltip.cpp", "dock_window.cpp", "dock_window_interaction.cpp"]
objects = [out / (s+".o") for s in sources + ["dock.cpp"]] + [out/"preview.o"]
if not test:
    overlay.mkdir(parents=True, exist_ok=True)
    for name in sources + ["dock_tooltip.h", "dock_window.h"]:
        shutil.copyfile(original/name, overlay/name)
    for patch in ("new-window.patch", "dock.patch"):
        subprocess.run(["patch", "-s", "-p1", "--fuzz=0", "-i", project/patch],
                       cwd=overlay, check=True)
    compile_files = [overlay/s for s in sources] + [project/"src/dock.cpp"]
else:
    command.extend(["-Wno-subobject-linkage", "-I"+str(tests), "-I"+str(tests/"shell"),
                    '-DCUTEFISH_SOURCE_DIR="'+str(fork/"src")+'"'])
    compile_files = [project/"tests/dock.cpp", tests/"gtest_toolkit_main.cpp", tests/"loop_test_util.cpp"]

def compile_source(path):
    target = out / (("test-" if test else "") + path.name + ".o")
    if (not target.exists() or max(path.stat().st_mtime, (project/"src/dock_preview.h").stat().st_mtime,
                                  (project/"src/preview.h").stat().st_mtime, (project/"dock.patch").stat().st_mtime,
                                  (project/"new-window.patch").stat().st_mtime,
                                  Path(__file__).stat().st_mtime) >= target.stat().st_mtime):
        subprocess.run([*command, "-c", path, "-o", target], check=True)
    return target

with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
    built = list(pool.map(compile_source, compile_files))
# Reuse the original link order and feature flags without changing the fork.
link = shlex.split((cmake/"CMakeFiles/cutefish-compositor.dir/link.txt").read_text())
i = link.index("-o")
main = [a for a in link[:i] if a.endswith(".o")]
libs = ["-l:libpipewire-0.3.so.0" if lib == "-lpipewire-0.3" else lib for lib in link[i+2:]]
if test:
    gtest = fork/"sysroot/usr/lib/x86_64-linux-gnu/libgtest.a"
    main = [*built, gtest if gtest.exists() else "-lgtest"]
binary = out / ("dock-test" if test else "cutefish-compositor")
subprocess.run(["c++", "-pthread", "-o", binary, *main, *objects,
                "-Wl,--start-group", *libs, "-Wl,--end-group"], cwd=cmake, check=True)
if not test:
    shutil.copyfile(fork/"src/LICENSE", out/"LICENSE.cutefish")
