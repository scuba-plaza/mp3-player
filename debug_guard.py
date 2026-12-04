Import("env")

import re
from pathlib import Path

project = Path(env.subst("$PROJECT_DIR")).resolve()
debug_sources = Path(env.subst("$PROJECT_SRC_DIR")).resolve() / "wrover_debug"


def files_read():
    build = Path(env.subst("$BUILD_DIR")).resolve()
    linked = re.findall(r"^LOAD (.+\.o)$", (build / env.subst("${PROGNAME}.map")).read_text(), re.MULTILINE)
    objects = [path for path in ((project / name).resolve() for name in linked) if path.is_relative_to(build / "src")]
    if "-MMD" not in env.GetProjectOption("build_src_flags") or not objects:
        return None
    read = set()
    for path in objects:
        listing = path.with_suffix(".d")
        if not listing.exists():
            return None
        names = listing.read_text().split(": ", 1)[1].replace("\\\n", " ").split()
        read.update((project / name).resolve() for name in names)
    return read


def check(target, source, env):
    read = files_read()
    if read is None:
        print("debug_guard.py: the list of files this build read is missing, so it cannot be checked")
        return 1
    debug = sorted(str(path.relative_to(project)) for path in read if path.is_relative_to(debug_sources))
    expected = env.GetProjectOption("custom_debug_code")
    if expected == "forbidden" and debug:
        print("debug_guard.py: this release build read debug files:", *debug, sep="\n  ")
        return 1
    if expected == "required" and not debug:
        print("debug_guard.py: this debug build read no debug file, so the release check cannot be trusted")
        return 1
    print(f"debug_guard.py: {len(read)} files read, {len(debug)} of them debug files, as {expected}")
    return 0


env.AddPostAction("$BUILD_DIR/${PROGNAME}.elf", env.VerboseAction(check, "Checking for debug code"))
