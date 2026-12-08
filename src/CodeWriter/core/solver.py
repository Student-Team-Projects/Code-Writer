from ..utils.config_loader import Config
from ..utils.file_validator import fileValidator
from ..utils.exceptions import ExecutionError, SolverException, CompilationError
from ..utils.logger import get_logger, pretty_print_message

from .compiler import Compiler
from .runner import Runner
from .client import Client
from .tester import Tester

import os
import re

BASE_DIR = os.path.dirname(__file__)
PROJECT_ROOT = os.path.abspath(os.path.join(BASE_DIR, "../../.."))
logger = get_logger(__name__)

THINK_BLOCK = re.compile(r"<think>.*?</think>", re.DOTALL | re.IGNORECASE)
CODE_BLOCK = re.compile(r"```[ \t]*([A-Za-z0-9+#_-]*)[^\n]*\n(.*?)```", re.DOTALL)
CPP_TAGS = {"", "cpp", "c++", "cc", "cxx", "c"}


def extract_code(reply: str) -> str:
    """Return the C++ source from a model reply.

    Takes the longest fenced block tagged as C++ (or untagged). Replies without fences are used as they
    are, minus any <think> block.
    """
    text = THINK_BLOCK.sub("", reply)
    blocks = [code for tag, code in CODE_BLOCK.findall(text) if tag.lower() in CPP_TAGS]
    if blocks:
        return max(blocks, key=len).strip() + "\n"
    return text.strip() + "\n"


def read_if_exists(path: str) -> str:
    """Output and stderr files may be missing when the program never started."""
    return fileValidator.read_file(path) if os.path.isfile(path) else ""


class Solver:

    def __init__(self, path: str):
        self.directory_path = path
        self.client = None
        self.config = Config()

        self.system_path = PROJECT_ROOT + self.config.get("path", "system_path")
        self.user_task_path = PROJECT_ROOT + self.config.get("path", "user_task_path")
        self.error_fix_path = PROJECT_ROOT + self.config.get("path", "error_fix_path")

        self.public_tests_path = os.path.join(path, self.config.get("path", "public_tests"))
        self.tests_secret_path = os.path.join(path, self.config.get("path", "private_tests"))
        self.problem_problem_path = os.path.join(path, self.config.get("path", "problem_description"))
        self.solution_path = os.path.join(path, self.config.get("path", "source_file"))

        self.compiler = Compiler()
        self.max_attempts = self.config.get("parameters", "max_attempts")
        self.runner = Runner()
        self.tester = Tester()

        self.prepare_system()
        self.prepare_user_task()

        self.last_error = None

    def prepare_system(self):
        self.system = fileValidator.read_file(self.system_path)
        self.system = self.system.format(**self.config.get("environment"))

    def prepare_user_task(self):
        task = fileValidator.read_file(self.user_task_path)
        description = fileValidator.read_file(self.problem_problem_path)

        # Description
        task = task.replace("{description}", description)

        # Example Input
        input_path = os.path.join(self.public_tests_path, self.config.get("path", "input_folder"))
        test_inputs = fileValidator.read_files(input_path)

        test_block_inputs = "\n-------------------------\n".join(test_inputs)
        task = task.replace("{example_input}", test_block_inputs)

        # Example Output
        output_path = os.path.join(self.public_tests_path, self.config.get("path", "expected_output_folder"))
        test_outputs = fileValidator.read_files(output_path)

        test_block_outputs = "\n-------------------------\n".join(test_outputs)
        task = task.replace("{example_output}", test_block_outputs)

        self.user_task = task

    def prepare_error_fix(self):
        error_fix = fileValidator.read_file(self.error_fix_path)
        if self.last_error["secret"]:
            self.last_error["error_details"] = "This test is secret"
        self.error_fix = error_fix.format(**self.last_error)

    def _save_solution(self, reply: str) -> str:
        self.last_response = extract_code(reply)
        with open(self.solution_path, "w", encoding="utf-8") as f:
            f.write(self.last_response)
        return self.last_response

    def begin_chat(self):
        if self.client is not None:
            raise SolverException("Conversation has been already started.")

        self.client = Client(system=self.system, model=self.config.get("model", "model"))
        return self._save_solution(self.client.chat(self.user_task))

    def continue_chat(self):
        if self.client is None:
            raise SolverException("Conversation has not been started")

        self.prepare_error_fix()
        return self._save_solution(self.client.chat(self.error_fix))

    def validate(self, dir: str, secret: bool) -> bool:
        # Compile
        try:
            binary = self.compiler.compile(self.solution_path)
        except CompilationError as e:
            self.last_error = {
                "failure_type": "Compilation Error",
                "error_details": "Failed to compile to binary: " + str(e),
                "secret": secret
            }
            return False

        input_dir = os.path.join(dir, self.config.get("path", "input_folder"))
        expected_dir = os.path.join(dir, self.config.get("path", "expected_output_folder"))
        error_dir = os.path.join(dir, self.config.get("path", "error_folder"))
        output_dir = os.path.join(dir, self.config.get("path", "output_folder"))

        input_files = sorted(os.listdir(input_dir))
        expected_files = sorted(os.listdir(expected_dir))

        if input_files != expected_files:
            raise SolverException(f"Test files in {input_dir} and {expected_dir} do not match.")

        for filename in input_files:
            # Run
            input_path = os.path.join(input_dir, filename)
            expected_path = os.path.join(expected_dir, filename)
            output_path = os.path.join(output_dir, filename)
            error_path = os.path.join(error_dir, filename)

            try:
                self.runner.run(binary, input_path, output_path, error_path)
            except ExecutionError as e:
                self.last_error = {"failure_type": "Execution Error",
                                   "input": input_path,
                                   "output": output_path,
                                   "error_file": error_path,
                                   "secret": secret,
                                   "error_details": (
                                        f" Runtime error: {str(e)}\n While running following test: \n---INPUT---\n" +
                                        fileValidator.read_file(input_path) + "\n---OUTPUT---\n" +
                                        read_if_exists(output_path) + "\n---EXPECTED---\n" +
                                        fileValidator.read_file(expected_path) + "\n---ERROR---\n" +
                                        read_if_exists(error_path) + "\n")}
                return False

            result = self.tester.compare_files(expected_path, output_path)
            if not result:
                self.last_error = {"failure_type": "Test Case Failure",
                                   "input": input_path,
                                   "expected": expected_path,
                                   "output": output_path,
                                   "error_file": error_path,
                                   "secret": secret,
                                   "error_details": (
                                            f" Mismatch in following test: \n---INPUT---\n" +
                                            fileValidator.read_file(input_path) + "\n---OUTPUT---\n" +
                                            read_if_exists(output_path) + "\n---EXPECTED---\n" +
                                            fileValidator.read_file(expected_path) + "\n---ERROR---\n" +
                                            read_if_exists(error_path) + "\n")}
                return False

        return True

    def validate_public(self) -> bool:
        pretty_print_message("RUNNING", "Running public tests...")
        return self.validate(self.public_tests_path, False)

    def validate_secret(self) -> bool:
        if not os.path.isdir(self.tests_secret_path):
            logger.warning("No secret tests in %s, skipping them.", self.tests_secret_path)
            return True
        pretty_print_message("RUNNING", "Running secret tests...")
        return self.validate(self.tests_secret_path, True)
