# Building with MariaDB Connector/C 3.4.11

The tested client release is MariaDB Connector/C **v3.4.11**, commit
`be67a4fc1e0493913732df90e562f122bff9dfe3`, from
<https://github.com/mariadb-corporation/mariadb-connector-c>.
This is the client library linked into AMXX, not the database server version.

Keep the existing dependency checkout until the new build and database connection
have been verified. All paths below are relative to the AMXX repository root.
`build_deps/` and `obj-*/` are ignored build directories.

```sh
git clone --depth 1 --branch v3.4.11 https://github.com/mariadb-corporation/mariadb-connector-c.git build_deps/mariadb-connector-c-3.4.11
```

## Windows x86

Use the Visual Studio 2019 x86 developer command prompt. The verified environment
uses MSVC v142 (14.29.30133, compiler 19.29.30159), Windows SDK 10.0.26100.0,
and Python 3.12.10.

```bat
cmake -S build_deps/mariadb-connector-c-3.4.11 -B build_deps/mariadb-connector-c-3.4.11-windows-build -G "Visual Studio 16 2019" -A Win32 -T "v142,version=14.29.30133" -DCMAKE_SYSTEM_VERSION=10.0.26100.0 -DINSTALL_INCLUDEDIR=include -DINSTALL_LIBDIR=lib -DWITH_UNIT_TESTS=OFF -DWITH_CURL=OFF -DWITH_SSL=SCHANNEL -DWITH_MSI=OFF -DCLIENT_PLUGIN_CACHING_SHA2_PASSWORD=STATIC -DCLIENT_PLUGIN_SHA256_PASSWORD=STATIC -DCLIENT_PLUGIN_CLIENT_ED25519=STATIC
cmake --build build_deps/mariadb-connector-c-3.4.11-windows-build --config RelWithDebInfo --parallel 4
cmake --install build_deps/mariadb-connector-c-3.4.11-windows-build --config RelWithDebInfo --prefix build_deps/mariadb-connector-c-3.4.11-windows
set "CL=/FS"
mkdir obj-windows-mariadb-3.4.11
cd obj-windows-mariadb-3.4.11
python ../configure.py --enable-optimize --metamod ../../metamod-hl1 --hlsdk ../../hlsdk --mysql ../build_deps/mariadb-connector-c-3.4.11-windows --disable-auto-versioning
ambuild
cd ..
```

The module links `lib/mariadbclient.lib` with the static MSVC runtime and Schannel.
The resulting `mysql_amxx.dll` does not require `libmariadb.dll`.

## Linux x86

Use a compiler with 32-bit C/C++ support, NASM, AMBuild, and **32-bit** OpenSSL
development libraries. On Debian, enable the `i386` package architecture before
installing `g++-multilib`, `libssl-dev:i386`, and `nasm`.
Set `OPENSSL_I386_LIBDIR` in the shell to the directory containing the target
system's 32-bit OpenSSL libraries before running these commands.

```sh
cmake -S build_deps/mariadb-connector-c-3.4.11 -B build_deps/mariadb-connector-c-3.4.11-linux-build -DCMAKE_C_FLAGS=-m32 -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo -DINSTALL_INCLUDEDIR=include -DINSTALL_LIBDIR=lib -DWITH_UNIT_TESTS=OFF -DWITH_CURL=OFF -DWITH_SSL=OPENSSL -DOPENSSL_SSL_LIBRARY="$OPENSSL_I386_LIBDIR/libssl.so" -DOPENSSL_CRYPTO_LIBRARY="$OPENSSL_I386_LIBDIR/libcrypto.so" -DCLIENT_PLUGIN_CACHING_SHA2_PASSWORD=STATIC -DCLIENT_PLUGIN_SHA256_PASSWORD=STATIC -DCLIENT_PLUGIN_CLIENT_ED25519=STATIC
cmake --build build_deps/mariadb-connector-c-3.4.11-linux-build --parallel 4
cmake --install build_deps/mariadb-connector-c-3.4.11-linux-build --prefix "$PWD/build_deps/mariadb-connector-c-3.4.11-linux"
mkdir -p obj-linux-mariadb-3.4.11
cd obj-linux-mariadb-3.4.11
python3 ../configure.py --enable-optimize --metamod ../../metamod-hl1 --hlsdk ../../hlsdk --mysql ../build_deps/mariadb-connector-c-3.4.11-linux --disable-auto-versioning
ambuild
cd ..
```

The OpenSSL library directory depends on the target distribution. The static Connector/C archive
is PIC and links the system's 32-bit OpenSSL libraries dynamically. The resulting
module must run on a system providing compatible 32-bit OpenSSL and glibc.
Build on the oldest supported deployment baseline rather than distributing a
binary built on a newer distribution to an older server.

The full repository build with GCC 14 currently stops in the existing AMTL
headers with `-Werror=template-id-cdtor`. The individual MySQL module was compiled
and linked successfully with GCC 14, and its shared-library dependencies resolve.
This dependency update does not change the vendored AMTL headers.

## Compatibility and verification

- The SHA-2 and ed25519 authentication plugins are compiled into the client
  library. Other optional dynamic authentication plugins require their own
  deployment configuration.
- TLS is enabled. Connector/C 3.4.11 enables certificate verification by default;
  existing deployments must provide an appropriate trust configuration.
- Test real SQLX and DBI connections, threaded queries, NULL handling, character
  sets, authentication, and TLS before deploying the new module. Build success
  does not verify a connection to a database server.
- Run the build-selection regressions with `python tests/buildscripts/test_mysql_builder.py`.
  Legacy source-tree connector layouts remain supported.

Verified results for this update:

- Windows x86: complete AMXX build, packaged MySQL module, and no dependency on
  `libmariadb.dll`.
- Linux x86: PIC connector build, individual MySQL module build, and no unresolved
  dependencies or dependency on `libmariadb.so` in the verification environment.
- Both platforms: Connector/C reports 3.4.11, `mysql_init` succeeds, and built-in
  SHA-2 and ed25519 authentication plugins are found without a database connection.
- Database-server authentication, SQL queries, and TLS connections remain untested.
