"""Verify a generated ZIP; optionally smoke-test with user-supplied assets.

Usage: python tests/windows_package_test.py ARCHIVE.zip [DATA_DIRECTORY]
Only the packaged SDL executables are run. The original game is never run.
"""
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import tempfile
import zipfile


def verify(archive, assets=None):
    check = Path(tempfile.mkdtemp(prefix="package-check-", dir=archive.parent))
    unpack = check / "Распакованный комплект"
    with zipfile.ZipFile(archive) as source:
        assert source.testzip() is None, "ZIP integrity failure"
        names = source.namelist()
        assert len(names) == len(set(names)), "Duplicate ZIP entries"
        for name in names:
            path = PurePosixPath(name)
            assert not path.is_absolute() and ".." not in path.parts and "\\" not in name, "Invalid ZIP path"
        roots = {PurePosixPath(name).parts[0] for name in names}
        assert len(roots) == 1, "Expected one top-level package directory"
        source.extractall(unpack)
    bundle = unpack / roots.pop()
    files = {p.relative_to(bundle).as_posix() for p in bundle.rglob("*") if p.is_file()}
    expected = {}
    for line in (bundle / "SHA256SUMS.txt").read_text().splitlines():
        digest, name = line.split("  ", 1)
        assert name not in expected, "Duplicate manifest entry"
        expected[name] = digest
    assert files == set(expected) | {"SHA256SUMS.txt"}, "Manifest does not cover package contents"
    for name, digest in expected.items():
        assert hashlib.sha256((bundle / name).read_bytes()).hexdigest() == digest, f"Hash mismatch: {name}"
        assert (name.startswith("licenses/") or name in {
            "dynomite-sdl.exe", "dynomite-sav-export.exe", "dynomite-fossil-preview.exe",
            "README.txt", "BUILD.txt", "FOSSIL.txt"
        } or ("/" not in name and name.lower().endswith(".dll"))), f"Unexpected packaged file: {name}"
    for required in ("runtime/SDL2/LICENSE.txt", "runtime/gcc/COPYING3", "runtime/gcc/COPYING.RUNTIME",
                     "runtime/winpthreads/COPYING", "TinyXML2-LICENSE.txt", "SexyAppFramework-NOTICE.txt",
                     "audio/upstream/libxmp-COPYING.txt"):
        assert f"licenses/{required}" in files, f"Missing notice: {required}"
    # Restrict only the child processes' PATH. DLLs must come from the ZIP or
    # Windows; the compiler and MSYS2 SDK are unavailable through PATH here.
    env = os.environ.copy()
    env["SDL_AUDIODRIVER"] = "dummy"
    windows = Path(os.environ["SystemRoot"])
    env["PATH"] = str(windows / "System32") + os.pathsep + str(windows)
    results = []

    def run(arguments, expected_code=0, executable="dynomite-sdl.exe"):
        process = subprocess.run([str(bundle / executable), *arguments], cwd=check,
                                 env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
        log = process.stdout.decode("utf-8", errors="replace")
        (check / f"run-{len(results)}.log").write_text(log, encoding="utf-8")
        assert process.returncode == expected_code, f"Exit {process.returncode} for {arguments}: {log}"
        results.append({"executable": executable, "arguments": arguments, "exit": process.returncode})
        return log

    run(["--help"])
    fossil_preview = "dynomite-fossil-preview.exe" in files
    if fossil_preview:
        assert "FOSSIL.txt" in files, "Missing Fossil preview instructions"
        assert "Fossil campaign" in run(["--help"], executable="dynomite-fossil-preview.exe")
    assert "Usage: dynomite-sav-export" in run([], 1, "dynomite-sav-export.exe")
    assert "Platform smoke test passed" in run(["--platform-test", "--smoke-test"])
    run(["--smoke-test"], 1)  # No accidental dependency on the repository's data.
    if assets:
        destination = bundle / "assets"
        destination.mkdir()
        for name in ("data", "Images", "music", "properties", "sounds", "Stomped"):
            shutil.copytree(assets / name, destination / name)
        shutil.copy2(assets / "DEFAULT.EGG", destination / "DEFAULT.EGG")
        log = run(["--smoke-test"])
        assert "Play -> modes -> difficulty -> Back -> Exit No -> Exit Yes" in log, log
        assert str(destination) in log, "Adjacent assets were not selected"
        run(["--verify-images", "--verify-fonts"])
        # Exercise the packaged application's native Fossil importer against
        # supplied saves; read them in place without copying the original EXE.
        for slot in ("SLOT1.SAV", "SLOT3.SAV"):
            if (assets / slot).is_file():
                with (assets / slot).open("rb") as saved:
                    fossil_save = saved.read(20).split(b"\0", 1)[0] == b"Fossil Puzzle"
                if fossil_save:
                    assert "native save -> gameplay -> quit event" in run([
                        "--data-dir", str(assets), "--native-save", slot, "--smoke-test"])
        if fossil_preview:
            for mode in ("strategic", "panic"):
                assert "Museum" in run(["--smoke-test", "--mode", mode], executable="dynomite-fossil-preview.exe")
        # Move only this test's resource copies into the EXE directory. This
        # models a drop-in installation without copying or running Dynomite.exe.
        for entry in list(destination.iterdir()):
            shutil.move(str(entry), str(bundle / entry.name))
        destination.rmdir()
        log = run(["--smoke-test"])
        assert "Play -> modes -> difficulty -> Back -> Exit No -> Exit Yes" in log, log
        selected = [line[len("Game data: "):] for line in log.splitlines() if line.startswith("Game data: ")]
        assert len(selected) == 1 and Path(selected[0]) == bundle, "Drop-in data was not selected"
        run(["--verify-images", "--verify-fonts"])
        if fossil_preview:
            for mode in ("strategic", "panic"):
                assert "Museum" in run(["--smoke-test", "--mode", mode], executable="dynomite-fossil-preview.exe")
    report = {"archive": str(archive), "sha256": hashlib.sha256(archive.read_bytes()).hexdigest(),
              "fileCount": len(files), "dllCount": sum(name.endswith(".dll") for name in files),
              "minimalPath": env["PATH"], "runs": results, "directory": str(check)}
    (check / "verification.json").write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(report, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None)
