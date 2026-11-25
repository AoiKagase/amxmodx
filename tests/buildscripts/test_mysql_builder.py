"""Regression checks for static Connector/C installs and legacy build trees."""

import runpy
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace


SCRIPT = Path(__file__).resolve().parents[2] / 'modules/mysqlx/AMBuilder'


class MysqlBuilderTests(unittest.TestCase):
    def configure(self, platform, installed):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        prefix = Path(temporary.name)
        if installed:
            (prefix / 'lib').mkdir()
            library = 'mariadbclient.lib' if platform == 'windows' else 'libmariadbclient.a'
            (prefix / 'lib' / library).touch()
        compiler = SimpleNamespace(cxxincludes=[], defines=[], linkflags=[],
                                   vendor='msvc' if platform == 'windows' else 'gcc',
                                   version=1929)
        binary = SimpleNamespace(compiler=compiler, sources=[])
        builder = SimpleNamespace(target_platform=platform,
                                  currentSourcePath='modules/mysqlx',
                                  Add=lambda value: value)
        amxx = SimpleNamespace(mysql_path=str(prefix),
                               MetaModule=lambda *args: binary,
                               zlib=SimpleNamespace(binary='zlib'), modules=[])
        runpy.run_path(str(SCRIPT), init_globals={'builder': builder, 'AMXX': amxx})
        return prefix, compiler

    def test_windows_installed_static_connector(self):
        prefix, compiler = self.configure('windows', installed=True)
        self.assertIn(str(prefix / 'lib/mariadbclient.lib'), compiler.linkflags)
        for library in ('crypt32.lib', 'bcrypt.lib', 'secur32.lib'):
            self.assertIn(library, compiler.linkflags)

    def test_linux_installed_static_connector(self):
        prefix, compiler = self.configure('linux', installed=True)
        self.assertIn(str(prefix / 'lib/libmariadbclient.a'), compiler.linkflags)
        for library in ('-lssl', '-lcrypto', '-ldl'):
            self.assertIn(library, compiler.linkflags)

    def test_windows_legacy_source_tree(self):
        prefix, compiler = self.configure('windows', installed=False)
        self.assertIn(str(prefix / 'libmariadb/RelWithDebInfo/libmariadb.lib'),
                      compiler.linkflags)

    def test_linux_legacy_source_tree(self):
        prefix, compiler = self.configure('linux', installed=False)
        self.assertIn(str(prefix / 'libmariadb/libmariadbclient.a'), compiler.linkflags)


if __name__ == '__main__':
    unittest.main()
