"""Run with Python from an x86 MSVC developer shell."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
tests = root / "tests/runtime"


def run(*args):
    subprocess.run(args, cwd=work, check=True, timeout=120)


def test(name, *sources):
    run("cl", "/nologo", "/EHsc", "/std:c++17", "/DWIN32", optimization,
        "/I" + str(root / "public"), "/I" + str(root / "public/amtl"),
        "/I" + str(tests / "stubs"), tests / (name + ".cpp"), *sources)
    run(work / (name + ".exe"))


for optimization in ("/Od", "/O2"):
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        (work / "data").mkdir()
        for db in ("sqlite", "mysqlx"):
            thread = root / "modules" / db / "thread"
            test("worker", "/I" + str(thread), thread / "ThreadWorker.cpp",
                 thread / "BaseWorker.cpp", thread / "WinThreads.cpp")
        ns = root / "modules/ns"
        test("titles", "/I" + str(ns), ns / "TitleManager.cpp")
        vault = root / "modules/nvault"
        sql = root / "modules/sqlite/sqlitepp"
        lib = root / "third_party/sqlite"
        run("cl", "/nologo", "/c", lib / "sqlite3.c")
        test("storage", "/I" + str(vault), "/I" + str(sql), "/I" + str(lib),
             vault / "NVault.cpp", vault / "Binary.cpp", vault / "Journal.cpp",
             sql / "SqliteDriver.cpp", sql / "SqliteDatabase.cpp",
             sql / "SqliteQuery.cpp", sql / "SqliteResultSet.cpp", "sqlite3.obj")
