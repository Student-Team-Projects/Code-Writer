import os
import subprocess
import shutil
from pathlib import Path
from typing import Optional, Sequence

from ..utils.file_validator import FileValidator
from ..utils.exceptions import CompilationError
from ..utils.config_loader import Config
from ..utils.logger import get_logger, pretty_compilation_error

logger = get_logger(__name__)


class Compiler:
    def __init__(self):
        self.config = Config()
        self.compiler = self.config.get("environment", "compiler")
        self.default_flags = self.config.get("environment", "flags").split()


        if not shutil.which(self.compiler):
            raise EnvironmentError(f"Compiler {self.compiler} not found.")

    def compile(
        self, source_path: str, output_dir: Optional[str] = None, flags: Sequence[str] = ()
    ) -> str:
        validator = FileValidator()
        source = validator.validate(source_path)

        binary_path = validator.validate_and_create(
            output_dir, source.parent, source.stem
        )
        if os.name == "nt":  # g++ on Windows always writes <name>.exe
            binary_path = binary_path.with_suffix(".exe")

        # Default flags always apply; extra ones are appended, keeping order and dropping repeats
        flags = list(dict.fromkeys(self.default_flags + list(flags)))

        # Execute compilation
        cmd = [self.compiler, str(source), "-o", str(binary_path)]
        cmd.extend(flags)

        try:
            result = subprocess.run(cmd, capture_output=True, text=True, check=True)
        except subprocess.CalledProcessError as e:
            # Capture standard error from the compiler (e.g., syntax errors)
            logger.error("Compilation failed for '%s'", source.name)
            pretty_compilation_error(str(source), e.stderr)
            raise CompilationError(e.stderr.strip())
        except FileNotFoundError as e:
            raise CompilationError(f"Compiler '{self.compiler}' not found.")
        except Exception as e:
            raise CompilationError(f"Unknown error occurred: {e}")

        return str(binary_path)


