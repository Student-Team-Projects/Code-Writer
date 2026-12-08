import os
import sys
import argparse

from CodeWriter.core.client import API_KEY_ENV
from CodeWriter.core.solver import Solver
from CodeWriter.utils.logger import get_logger


def main():
    parser = argparse.ArgumentParser(description="Code Writer — AI-powered code solver")
    parser.add_argument("path", help="Path to the problem directory (required)")
    parser.add_argument(
        "--profile",
        type=str,
        help="Config profile to use (overrides CODEWRITER_PROFILE env var)."
    )
    parser.add_argument(
        "-v", "--verbose",
        action="store_true",
        help="Enable verbose (DEBUG level) logging"
    )
    args = parser.parse_args()

    if args.profile:
        os.environ["CODEWRITER_PROFILE"] = args.profile

    logger = get_logger(__name__, level=10 if args.verbose else 20)

    if not os.getenv(API_KEY_ENV):
        print(f"Error: set the {API_KEY_ENV} environment variable to your Gemini API key.")
        sys.exit(2)

    logger.info(f"Starting solver for: {args.path}")
    solver = Solver(args.path)

    for attempt in range(1, solver.max_attempts + 1):
        if attempt == 1:
            logger.info("🔄 Attempt 1: Generating initial solution...")
            solver.begin_chat()
        else:
            logger.info(f"🔄 Attempt {attempt}: Fixing errors...")
            solver.continue_chat()

        logger.info("✓ Running validation...")
        # Secret tests run only after the public ones pass, so a public failure is what the model sees.
        if solver.validate_public() and solver.validate_secret():
            logger.info("✅ All tests passed! Solution is correct.")
            sys.exit(0)

    logger.error(f"❌ Failed after {solver.max_attempts} attempts")
    sys.exit(1)


if __name__ == "__main__":
    main()
