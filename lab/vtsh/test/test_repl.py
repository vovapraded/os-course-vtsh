import os
import pty
import select
import signal
import subprocess
import tempfile
import time
import unittest
from pathlib import Path


BINARY = Path(__file__).resolve().parents[1] / "build" / "bin" / "vtsh"


class ReplTests(unittest.TestCase):
    def run_shell(self, input_text, **kwargs):
        return subprocess.run(
            [str(BINARY)],
            input=input_text,
            text=True,
            capture_output=True,
            timeout=3,
            check=False,
            **kwargs,
        )

    def test_eof_exits_cleanly_without_prompt(self):
        result = self.run_shell("")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertEqual(result.stderr, "")

    def test_blank_lines_are_ignored(self):
        result = self.run_shell("\n  \t  \n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertEqual(result.stderr, "")

    def test_parses_program_and_arguments(self):
        result = self.run_shell("  /bin/echo   hello\tworld  ")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "hello world\n")
        self.assertEqual(result.stderr, "")

    def test_program_without_arguments(self):
        result = self.run_shell("/bin/true\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")

    def test_long_line(self):
        text = "a" * 4096
        result = self.run_shell(f"/bin/echo {text}\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, text + "\n")

    def test_accepts_many_arguments(self):
        words = ["/bin/echo", *[f"arg{index}" for index in range(128)]]
        result = self.run_shell(" ".join(words) + "\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, " ".join(words[1:]) + "\n")

    def test_exit_stops_reading_commands(self):
        result = self.run_shell("  exit  \n/bin/echo should-not-run\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertEqual(result.stderr, "")

    def test_exit_with_arguments_reports_error_and_continues(self):
        result = self.run_shell("exit 7\n/bin/echo next\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "next\n")
        self.assertEqual(
            result.stderr, "vtsh: exit: arguments are not supported yet\n"
        )

    def test_failed_exec_does_not_stop_shell(self):
        result = self.run_shell("/no/such/vtsh-command\n/bin/echo still-running\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "still-running\n")
        self.assertIn("/no/such/vtsh-command", result.stderr)

    def test_missing_program_returns_127(self):
        result = self.run_shell("/no/such/vtsh-command\n")
        self.assertEqual(result.returncode, 127)

    def test_nonexecutable_file_returns_126(self):
        with tempfile.TemporaryDirectory() as directory:
            file = Path(directory) / "not-executable"
            file.write_text("data", encoding="utf-8")
            file.chmod(0o644)
            result = self.run_shell(f"{file}\n")
        self.assertEqual(result.returncode, 126)
        self.assertIn(str(file), result.stderr)

    def test_environment_is_inherited(self):
        environment = os.environ.copy()
        environment["VTSH_LAB_TEST"] = "inherited"
        result = self.run_shell(
            "/usr/bin/printenv VTSH_LAB_TEST\n", env=environment
        )
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "inherited\n")

    def test_cd_changes_directory_for_following_program(self):
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory).resolve()
            result = self.run_shell(
                f"cd {target.name}\n/bin/pwd\n/usr/bin/printenv PWD\n",
                cwd=target.parent,
                env={**os.environ, "PWD": str(target.parent)},
            )
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout.splitlines(), [str(target), str(target)])

    def test_cd_without_arguments_uses_home(self):
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory).resolve()
            environment = os.environ.copy()
            environment["HOME"] = directory
            result = self.run_shell(
                "cd\n/bin/pwd\n/usr/bin/printenv PWD\n", cwd="/", env=environment
            )
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout.splitlines(), [str(target), str(target)])

    def test_cd_failure_is_a_command_error(self):
        result = self.run_shell("cd /no/such/vtsh-directory\n")
        self.assertEqual(result.returncode, 1)
        self.assertIn("vtsh: cd", result.stderr)

    def test_last_status_is_returned_on_eof_and_exit(self):
        self.assertEqual(self.run_shell("/bin/false\n").returncode, 1)
        self.assertEqual(self.run_shell("/bin/false\nexit\n").returncode, 1)
        self.assertEqual(self.run_shell("/bin/false\n/bin/true\n").returncode, 0)

    def test_signaled_child_sets_status_and_shell_continues(self):
        with tempfile.TemporaryDirectory() as directory:
            program = Path(directory) / "stop-by-signal"
            program.write_text(
                "#!/usr/bin/env python3\n"
                "import os\n"
                "import signal\n"
                "os.kill(os.getpid(), signal.SIGTERM)\n",
                encoding="utf-8",
            )
            program.chmod(0o755)

            self.assertEqual(self.run_shell(f"{program}\n").returncode, 143)
            result = self.run_shell(f"{program}\n/bin/echo alive\n")

        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "alive\n")

    def test_ctrl_c_discards_partial_command_and_redraws_prompt(self):
        pid, master = pty.fork()
        if pid == 0:
            try:
                os.execl(BINARY, str(BINARY))
            finally:
                os._exit(127)

        def close_shell():
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
            os.close(master)

        self.addCleanup(close_shell)

        def read_prompt():
            output = b""
            deadline = time.monotonic() + 3
            while not output.endswith(b"vtsh> "):
                timeout = max(0, deadline - time.monotonic())
                self.assertTrue(select.select([master], [], [], timeout)[0], output)
                chunk = os.read(master, 4096)
                self.assertTrue(chunk, output)
                output += chunk
            return output

        read_prompt()
        os.write(master, b"exit\x03")
        self.assertIn(b"\nvtsh> ", read_prompt())
        os.write(master, b"/bin/echo alive\n")
        self.assertIn(b"\nalive\r\nvtsh> ", read_prompt())

    def test_background_operator_is_rejected_before_execution(self):
        result = self.run_shell("/bin/echo hidden &\n/bin/echo alive\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "alive\n")
        self.assertIn("vtsh: syntax error", result.stderr)

    def test_pipeline_passes_data(self):
        result = self.run_shell("/bin/echo hi | /usr/bin/wc -c\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout.strip(), "3")
        self.assertEqual(result.stderr, "")

    def test_many_stage_pipeline_passes_data(self):
        for cat_count in (1, 3):
            with self.subTest(stages=cat_count + 2):
                line = " | ".join(
                    ["/bin/echo hello", *(["/bin/cat"] * cat_count), "/usr/bin/wc -c"]
                )
                result = self.run_shell(line + "\n")
                self.assertEqual(result.returncode, 0)
                self.assertEqual(result.stdout.strip(), "6")
                self.assertEqual(result.stderr, "")

    def test_pipeline_reader_reaches_eof(self):
        for line in ("/bin/true | /bin/cat", "/bin/true | /bin/cat | /bin/cat"):
            with self.subTest(line=line):
                result = self.run_shell(line + "\n")
                self.assertEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "")
                self.assertEqual(result.stderr, "")

    def test_pipeline_returns_last_stage_status(self):
        self.assertEqual(self.run_shell("/bin/false | /bin/true\n").returncode, 0)
        self.assertEqual(self.run_shell("/bin/true | /bin/false\n").returncode, 1)
        self.assertEqual(
            self.run_shell("/bin/false | /bin/false | /bin/true\n").returncode, 0
        )
        self.assertEqual(
            self.run_shell("/bin/true | /bin/true | /bin/false\n").returncode, 1
        )

    def test_pipeline_with_builtin_is_rejected_before_execution(self):
        for line in (
            "/bin/echo hidden ; exit | /bin/cat",
            "exit | /bin/cat",
            "/bin/echo hidden | cd /",
        ):
            with self.subTest(line=line):
                result = self.run_shell(f"{line}\n/bin/echo alive\n")
                self.assertEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "alive\n")
                self.assertIn("builtins cannot be used in pipelines", result.stderr)

    def test_pipeline_combines_with_sequence_and_and(self):
        result = self.run_shell(
            "/bin/false ; /bin/echo hi | /usr/bin/wc -c && /bin/echo ok\n"
        )
        self.assertEqual(result.returncode, 0)
        self.assertEqual([line.strip() for line in result.stdout.splitlines()], ["3", "ok"])
        self.assertEqual(result.stderr, "")

    def test_pipeline_status_controls_and_or(self):
        success = self.run_shell("/bin/false | /bin/true && /bin/echo yes\n")
        failure = self.run_shell("/bin/true | /bin/false || /bin/echo fallback\n")
        self.assertEqual((success.returncode, success.stdout), (0, "yes\n"))
        self.assertEqual((failure.returncode, failure.stdout), (0, "fallback\n"))

    def test_skipped_pipeline_creates_no_process(self):
        result = self.run_shell(
            "/bin/false && /no/such/vtsh-command | /bin/cat || /bin/echo recovered\n"
            "/bin/true || /no/such/vtsh-command | /bin/cat && /bin/echo after\n"
        )
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "recovered\nafter\n")
        self.assertEqual(result.stderr, "")

    def test_sequence_runs_after_failure(self):
        result = self.run_shell("/bin/false ; /bin/echo next\n")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "next\n")
        self.assertEqual(result.stderr, "")

    def test_and_runs_only_after_success(self):
        success = self.run_shell("/bin/true && /bin/echo yes\n")
        failure = self.run_shell("/bin/false && /bin/echo hidden\n")
        self.assertEqual((success.returncode, success.stdout), (0, "yes\n"))
        self.assertEqual((failure.returncode, failure.stdout), (1, ""))

    def test_or_runs_only_after_failure(self):
        failure = self.run_shell("/bin/false || /bin/echo fallback\n")
        success = self.run_shell("/bin/true || /bin/echo hidden\n")
        self.assertEqual((failure.returncode, failure.stdout), (0, "fallback\n"))
        self.assertEqual((success.returncode, success.stdout), (0, ""))

    def test_chain_skips_program_without_creating_a_process(self):
        result = self.run_shell(
            "/bin/false && /no/such/vtsh-command || /bin/echo recovered\n"
            "/bin/true || /no/such/vtsh-command && /bin/echo after\n"
        )
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "recovered\nafter\n")
        self.assertEqual(result.stderr, "")

    def test_exit_in_chain_stops_shell(self):
        result = self.run_shell("/bin/false ; exit ; /bin/echo hidden\n")
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout, "")

    def test_incomplete_chain_is_rejected_before_execution(self):
        for line in (
            "; /bin/echo hidden",
            "/bin/echo hidden &&",
            "/bin/echo hidden || ; /bin/echo hidden",
            "| /bin/echo hidden",
            "/bin/echo hidden |",
            "/bin/echo hidden | | /bin/echo hidden",
            "/bin/echo hidden | /bin/cat &&",
        ):
            with self.subTest(line=line):
                result = self.run_shell(f"{line}\n/bin/echo alive\n")
                self.assertEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "alive\n")
                self.assertIn("vtsh: syntax error: expected a command", result.stderr)


if __name__ == "__main__":
    unittest.main()
