# TODO

## Security, Memory, and Optimization Review Follow-ups

### 1. Fix unbounded command parsing in core command registration

- Priority: High
- Area: security / memory corruption
- Files: `amxmodx/CCmd.cpp`
- Reference: `CmdMngr::Command::Command`, line 37
- Problem: `sscanf(pcmd, "%s %s", szCmd, szArg)` writes into two 64-byte stack buffers without width limits.
- Risk: A plugin registering an overly long command string may corrupt stack memory or crash the server.
- Fix: Replace with bounded parsing, for example `"%63s %63s"`, or use a safer tokenizer that preserves current command/argument behavior.
- Verification: Add or run a command registration test using a command string longer than 63 characters and confirm truncation or rejection without crash.

### 2. Bound fakemeta AlertMessage formatting

- Priority: High
- Area: security / memory corruption
- Files: `modules/fakemeta/forward.cpp`
- Reference: `AlertMessage` and `AlertMessage_post`, lines 277 and 288
- Problem: Both functions write formatted text into `static char buf[2048]` using `vsprintf`.
- Risk: Long engine alert messages can overflow the static buffer. code-review-graph shows this function is part of the fakemeta engine-forward surface, so impact is not isolated.
- Fix: Replace `vsprintf` with `ke::SafeVsprintf`, `vsnprintf`, or an existing AMXX-safe formatting helper.
- Verification: Build fakemeta and test long alert output through the engine forward path.

### 3. Restore reproducible AMTL dependency handling

- Priority: High
- Area: supply chain / build reproducibility
- Files: `public/amtl`, `.gitmodules`
- Problem: `public/amtl` changed from a submodule gitlink to a plain text file containing `../../amtl/amtl`.
- Risk: Builds depend on an untracked sibling directory and no longer pin the dependency revision.
- Fix: Restore the git submodule entry at the expected commit or intentionally vendor AMTL as normal tracked files with provenance documented.
- Verification: Fresh clone with submodules should build without requiring any sibling checkout.

### 4. Replace SQLite 3.51.0 experimental amalgamation

- Priority: High
- Area: correctness / availability / data corruption risk
- Files: `third_party/sqlite/sqlite3.c`, `third_party/sqlite/sqlite3.h`, `modules/sqlite/*`
- Problem: Vendored SQLite reports `3.51.0` and `SQLITE_SOURCE_ID ... -experimental`. Upstream has released post-3.51.0 fixes, including correctness and deadlock fixes.
- Risk: AMXX exposes SQLite to plugin-supplied SQL. code-review-graph reports hundreds of affected SQLite flows, including VDBE, PRAGMA, FTS, and allocator paths.
- Fix: Replace with an official latest stable SQLite amalgamation, or at minimum a release newer than 3.51.2. Record upstream version and source hash in the commit or PR.
- Verification: Build `modules/sqlite`, run `plugins/testsuite/sqlxtest.sma`, and check `sqlite3_libversion()` / `sqlite3_sourceid()` at runtime if practical.

### 5. Ensure Natural Selection title parsing is NUL-terminated

- Priority: Medium
- Area: memory safety
- Files: `modules/ns/TitleManager.cpp`
- Reference: `TitleManager::LoadTitles`, lines 97 and 147
- Problem: `memcpy(KeyName, TempBuffer, sizeof(KeyName)-1)` and `memcpy(Data, TempBuffer, sizeof(Data)-1)` do not guarantee NUL termination.
- Risk: Long lines in `titles.txt` can make later string construction read past the destination buffer.
- Fix: Use `ke::SafeSprintf`, bounded copy with explicit terminator, or assign directly to `std::string`.
- Verification: Test with 511+ byte key lines and 2047+ byte data lines.

### 6. Fix SQL worker queue synchronization

- Priority: Medium
- Area: race condition / shutdown reliability
- Files: `modules/sqlite/thread/ThreadWorker.cpp`, `modules/sqlite/thread/ThreadWorker.h`, `modules/mysqlx/thread/ThreadWorker.cpp`, `modules/mysqlx/thread/ThreadWorker.h`
- Reference: `RunThread`, `Stop`, `Unpause`
- Problem: `m_ThreadQueue.size()` is checked outside `m_QueueLock` during stop/flush, and `m_Waiting` / `m_FlushType` use `volatile` instead of consistent mutex-protected access.
- Risk: Rare missed wakeups, shutdown hangs, or queue flush inconsistencies under threaded SQL load.
- Fix: Guard queue size checks and waiting flags with the same mutex, or move to a condition-variable style design if available in the project thread abstraction.
- Verification: Stress `SQL_ThreadQuery` with queued work while unloading/reloading modules or shutting down.

### 7. Review SQLite compile-time feature surface

- Priority: Medium
- Area: optimization / attack surface reduction
- Files: `modules/sqlite/AMBuilder`, `third_party/sqlite/sqlite3.c`
- Problem: The SQLite module currently builds the full amalgamation with very few feature-reduction defines.
- Risk: More SQL features increase parser/runtime surface, CPU/memory DoS potential, and binary size.
- Fix: Identify unused SQLite features and consider `SQLITE_OMIT_*` or runtime limits that preserve AMXX API compatibility.
- Verification: Compare binary size and run SQLite plugin tests before and after feature restrictions.

## Runtime reliability

- [x] P0-01 Preserve the vault and journal on save or recovery failure.
- [x] P1-02 Release journals on every close and failed open.
- [x] P1-01 Release SQLite error messages after copying.
- [x] P1-03 Bound SQLite lock waits to five seconds.
- [x] P1-04 Reject oversized command tokens before registering callbacks.
- [x] P1-05 Bound both fakemeta alert formatters.
- [x] P2-02 Read complete title lines safely.
- [x] P2-01 Synchronize worker shutdown in both SQL drivers.

Checks above track implementation. Integration checks remain open below.

### Regression results

Run `python tests/runtime/run.py` from an x86 MSVC developer shell.
Both /Od and /O2 passed with a standalone SDK stub and assertions enabled.

- nVault previously overwrote the snapshot and discarded recovery records on failure.
  Temporary replacement, append-mode replay and scoped ownership passed 1,000
  open/close cycles, a blocked save, recovery and truncated journal checks.
- SQLite previously retained error strings and retried busy locks indefinitely.
  Allocator usage stayed within 4 KiB of baseline across 10,000 failures.
  An exclusive lock returned SQLITE_BUSY within the 4 to 10 second test window.
- SQL workers previously relied on separate wake signals and unsynchronized state.
  Both drivers passed 1,000 pause, stop and restart cycles with exactly one
  completion per task. The configured shutdown batch size is unchanged.
- Title parsing now rejects oversized lines and owns stored strings.
  Boundary lengths, skipped data and a final line without newline passed.

Windows x86 Debug and Release builds passed with Metamod, HLSDK and
MariaDB Connector/C. Each package contained 21 x86 DLLs, 49 plugins
and the generated version include.

### Remaining verification

- [ ] Verify all three command registration paths at 63 and 64 bytes and
  both bounded alert hooks at 2,047 and 2,048 bytes on a test server.
- [ ] Run test_nvault and SQLX normal, threaded and failure cases in Pawn.
- [ ] Run Linux builds, sanitizers and compare memory and timing against baseline.
- [ ] Verify timestamp-only recovery. Existing Touch journal behavior is unchanged.
