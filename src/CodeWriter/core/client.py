import os

from ..utils.exceptions import SolverException
from ..utils.logger import get_logger, pretty_display_code
from ..utils.prompt import Prompt

try:
    import google.genai as genai
except ImportError:
    genai = None

logger = get_logger(__name__)

API_KEY_ENV = "GEMINI_API_KEY"


class Client:
    """Chat with a Gemini model. The API key is read only from the GEMINI_API_KEY environment variable."""

    def __init__(self, system: str, model: str):
        if genai is None:
            raise SolverException("google-genai is not installed: pip install google-genai")
        api_key = os.getenv(API_KEY_ENV)
        if not api_key:
            raise SolverException(f"Set the {API_KEY_ENV} environment variable to your Gemini API key.")

        self.system = system
        self.model_name = model
        self.prompt = Prompt(system)
        self._client = genai.Client(api_key=api_key)

    def chat(self, message: str) -> str:
        self.prompt.register_user_message(message)
        logger.info(f"→ Gemini {self.model_name}")

        # Send the whole conversation so fix-up requests keep the task and the previous code.
        contents = [
            {"role": "model" if m["role"] == "assistant" else "user", "parts": [{"text": m["content"]}]}
            for m in self.prompt.messages
        ]
        try:
            response = self._client.models.generate_content(
                model=self.model_name,
                contents=contents,
                config={"system_instruction": self.system} if self.system else None,
            )
        except Exception as e:
            raise SolverException(f"Gemini request failed: {e}") from e

        text = response.text
        if not text:
            raise SolverException("Gemini returned an empty response.")

        self.prompt.register_assistant_message(text)
        logger.info("Here is your generated code:")
        pretty_display_code(code=text, language="cpp", title="Generated Code")
        return text
