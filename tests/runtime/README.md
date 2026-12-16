# Runtime checks

Run `python tests/runtime/run.py` from an x86 MSVC developer shell.
The runner builds isolated debug and optimized tests in temporary storage.
It needs the AMTL submodule and bundled SQLite sources.

## Timing

1. Run `python tests/runtime/run.py --tasks-only --task-ref f6883563` for the baseline.
2. Run `python tests/runtime/run.py --tasks-only` on the same idle machine.
3. Compare optimized medians, P95, P99 and maxima in microseconds across 101 samples.
   Registration covers one batch. Idle time covers 100 scheduler ticks.
   The target is at least 50% less registration time for 10,000 tasks and
   no more than 5% regression for 100 tasks.

The SQL benchmark measures dispatch with synthetic callbacks. Measure real
frame times separately on a test server. Each driver checks the 2 ms budget
between callbacks and dispatches at most 32 per pass. A single slow callback
can exceed the budget. Plugin unload drains both pending and ready work.

SQLite synchronous queries allow 10 ms for lock contention from query start.
OS lock calls can exceed this time. Check that normal synchronous contention
stays below 50 ms. Worker queries retain the 5 second SQLite busy timeout.
The journal benchmark includes flushing 10,000 updates to the C runtime stream.
This does not guarantee physical disk durability.

## Isolated game server checks

Use disposable data and server console access. Run one admin plugin at a time.

1. With `admin.amxx`, use `amx_addadmin` with a fictitious account and a
   temporary test value. Check that neither the value nor the complete record
   appears in plugin messages. Verify the new account with `amx_reloadadmins`.
2. Repeat with `admin_sql.amxx` against SQLite and MySQL. Verify a name with
   an apostrophe round-trips. Set `amx_sql_table` to an invalid identifier and
   confirm reload leaves active permissions intact. Supported table names
   contain 1 to 63 ASCII letters, digits or underscores.
3. Test failed reads and successful empty reads separately. A failed reload
   preserves permissions. An empty source clears them. A failed SQL connection
   can fall back to the file on initial load only. SQL additions fail closed.
4. Load `plugins/testsuite/sqlxtest.sma` with a test database and run
   `sqlx_test_normal`, `sqlx_test_thread` and `sqlx_test_quote`. Record frame time
   and verify result delivery during normal operation and map change.
