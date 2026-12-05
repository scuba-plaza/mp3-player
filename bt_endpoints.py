Import("env")

import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

affected_sources = [
    "host/bluedroid/main/bte_init.c",
    "host/bluedroid/stack/avdt/avdt_ad.c",
    "host/bluedroid/stack/avdt/avdt_api.c",
    "host/bluedroid/stack/avdt/avdt_ccb.c",
    "host/bluedroid/stack/avdt/avdt_ccb_act.c",
    "host/bluedroid/stack/avdt/avdt_l2c.c",
    "host/bluedroid/stack/avdt/avdt_msg.c",
    "host/bluedroid/stack/avdt/avdt_scb.c",
    "host/bluedroid/stack/avdt/avdt_scb_act.c",
]

patched_sources = {
    "host/bluedroid/bta/av/bta_av_aact.c": "patches/bta_av_aact.patch",
}


def tool(name):
    return shutil.which(env.subst(name), path=env["ENV"]["PATH"])


def run(command):
    if subprocess.run(command).returncode != 0:
        sys.exit("bt_endpoints.py: building the Bluetooth archive failed")


def check_source_revision(libraries):
    built_from = re.search(r"^esp-idf: \S+ ([0-9a-f]+)", (libraries / "versions.txt").read_text(), re.MULTILINE)
    if built_from is None or not os.environ["ESP_IDF_REV"].startswith(built_from.group(1)):
        sys.exit("bt_endpoints.py: ESP_IDF_REV is not the revision in the Arduino libraries' versions.txt")


def check_affected_members(compiler, shipped):
    nm = subprocess.check_output([compiler, "-print-prog-name=nm"], text=True).strip()
    listing = subprocess.check_output([nm, str(shipped)], text=True)
    using = set()
    member = None
    for line in listing.splitlines():
        if line.endswith(".obj:"):
            member = line[: -len(".obj:")]
        elif line.endswith(" avdt_cb_ptr"):
            using.add(member)
    rebuilt = {Path(source).name for source in affected_sources}
    if using != rebuilt:
        sys.exit(f"bt_endpoints.py: affected_sources differs from the library's AVDTP files in {sorted(using ^ rebuilt)}")


def compile_flags(source_root, libraries, endpoints):
    include_dirs = sorted(
        str(path)
        for part in ("host/bluedroid", "common")
        for path in (source_root / part).rglob("include")
        if path.is_dir()
    )
    return [
        *[f"-I{path}" for path in include_dirs],
        "-iprefix",
        f"{libraries}/include/",
        f"@{libraries}/flags/includes",
        f"-I{libraries}/qio_qspi/include",
        f"@{libraries}/flags/defines",
        f"@{libraries}/flags/c_flags",
        "-Os",
        "-w",
        f"-DAVDT_NUM_SEPS={endpoints}",
    ]


def compile_object(compiler, flags, source, output):
    built = output / f"{source.name}.obj"
    run([compiler, *flags, "-c", str(source), "-o", str(built)])
    return str(built)


def patched_archive():
    libraries = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32-esp32-libs"))
    if "ESP_IDF_BT" not in os.environ or "ESP_IDF_REV" not in os.environ:
        sys.exit("bt_endpoints.py: ESP_IDF_BT and ESP_IDF_REV are not set, build inside 'nix develop'")
    check_source_revision(libraries)
    source_root = Path(os.environ["ESP_IDF_BT"])
    endpoints = int(env.GetProjectOption("custom_bt_stream_endpoints"))
    project = Path(env.subst("$PROJECT_DIR"))
    patches = {source: (project / patch).read_text() for source, patch in patched_sources.items()}
    shipped = libraries / "lib" / "libbt.a"
    output = Path(env.subst("$BUILD_DIR")) / "btstack"
    archive = output / "libbt.a"
    stamp = output / "inputs.json"
    compiler = tool("$CC")
    check_affected_members(compiler, shipped)
    flags = compile_flags(source_root, libraries, endpoints)
    inputs = json.dumps(
        [compiler, flags, affected_sources, patches, str(shipped), shipped.stat().st_size, shipped.stat().st_mtime_ns]
    )
    if archive.exists() and stamp.exists() and stamp.read_text() == inputs:
        return archive
    print(f"Rebuilding Bluetooth audio for {endpoints} stream endpoints")
    output.mkdir(parents=True, exist_ok=True)
    stamp.unlink(missing_ok=True)
    objects = [compile_object(compiler, flags, source_root / source, output) for source in affected_sources]
    for source, patch in patched_sources.items():
        copy = output / Path(source).name
        shutil.copyfile(source_root / source, copy)
        run([tool("patch"), "--quiet", "--fuzz=0", str(copy), str(project / patch)])
        objects.append(compile_object(compiler, flags, copy, output))
    shutil.copyfile(shipped, archive)
    run([tool("$AR"), "r", str(archive), *objects])
    stamp.write_text(inputs)
    return archive


archive = patched_archive()
env.Prepend(LIBPATH=[str(archive.parent)])
env.Depends("$BUILD_DIR/${PROGNAME}.elf", str(archive))
