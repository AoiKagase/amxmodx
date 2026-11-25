# MariaDB Connector/C update

## Scope and decisions

- Update the AMXX client dependency to MariaDB Connector/C v3.4.11, commit `be67a4fc1e0493913732df90e562f122bff9dfe3` from the official MariaDB repository.
- Preserve the existing dependency checkout and local generated files. Build the new dependency under ignored `build_deps/` directories.
- Support a CMake install prefix containing `include/mysql.h` and a static client library under `lib/`. Preserve legacy source-tree library paths as a fallback.
- Use x86 on Windows and Linux, the static MSVC runtime on Windows, PIC on Linux, and enabled TLS. Include the MySQL SHA-2 authentication plugins statically.
- No database credentials or machine-specific paths belong in committed materials.

## Tasks and acceptance

1. Verify the official release and build the connector for Windows x86 and Linux x86. Check the resulting architecture, version and enabled TLS backend.
2. Add regression coverage for installed-prefix selection and legacy paths, then update `modules/mysqlx/AMBuilder` to link the installed static connector and its platform TLS libraries.
3. Build the affected AMXX MySQL module on both platforms; inspect dependency loading and packaging. Document reproducible commands and any remaining server-side connection testing.

The update is not runtime-verified until the resulting module has been exercised against a database server. Compiler and linker success alone do not establish authentication or TLS compatibility.

## Verification evidence

- Installed-prefix tests failed on the original builder for Windows and Linux, then all four tests passed after the builder change; legacy-layout coverage remains passing.
- Both x86 connector builds completed with TLS and static SHA-2/ed25519 authentication plugins. A standalone program on each platform initialized the client and found all three requested authentication plugins.
- The Windows AMXX full build completed and its packaged MySQL module contains Connector/C 3.4.11 without a `libmariadb.dll` import.
- The Linux MySQL module compiled and linked against the static connector, contains version 3.4.11, is ELF32, and passed dependency resolution with no `libmariadb.so` dependency.
- The Linux full repository build is blocked by the existing AMTL `template-id-cdtor` diagnostic under GCC 14 in hamsandwich. A configure-time `CXXFLAGS` adjustment did not remove that error from the full build; no vendored code was modified.
- Real database connections and game-server execution remain untested.
