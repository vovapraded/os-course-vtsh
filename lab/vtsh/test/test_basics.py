import os

from base_test import BaseShellTest, VTSH_EXECUTABLE


class TestShellBasics(BaseShellTest):
    def test_empty_command(self):
        self.execute("", "")

    def test_simple_echo(self):
        self.execute("/bin/echo hello", "hello")
        self.execute(" /bin/echo    hello  world", "hello world")

    def test_multiple_commands(self):
        self.execute("/bin/echo hello\n/bin/echo world", "hello\nworld")

    def test_file_operations(self):
        self.add_test_file("./foo")

        self.execute("/usr/bin/touch ./foo", "")
        self.assertTrue(os.path.exists("./foo"))
        self.execute("/bin/rm ./foo", "")
        self.assertFalse(os.path.exists("./foo"))

    def test_multiple_file_operations(self):
        self.add_test_file("./bar")

        self.execute("/usr/bin/touch ./bar\n/bin/cat ./bar\n/usr/bin/wc -c bar\n/bin/rm ./bar", "0 bar")
        self.assertFalse(os.path.exists("./bar"))

    def test_stdin_interaction(self):
        self.execute("/bin/cat\nhello\nworld", "hello\nworld")

    def test_nested_shells(self):
        self.execute(f"{VTSH_EXECUTABLE}\nexit\n/bin/echo outer", "outer")

    def test_invalid_paths(self):
        status, stdout = self.shell.execute("/bin/cat /sys/proc/foo/bar")
        self.assertEqual(status, 1)
        self.assertEqual(stdout, "")

        status, stdout = self.shell.execute("/missing/program")
        self.assertEqual(status, 127)
        self.assertEqual(stdout, "")
