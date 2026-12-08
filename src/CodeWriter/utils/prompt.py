from typing import Dict, List


class Prompt:
    """Conversation history: the system prompt plus alternating user / assistant messages."""

    def __init__(self, system: str):
        self.system = system
        self.messages: List[Dict[str, str]] = []

    def register_user_message(self, message: str):
        self.messages.append({"role": "user", "content": message})

    def register_assistant_message(self, message: str):
        self.messages.append({"role": "assistant", "content": message})

    def get_messages(self) -> List[Dict[str, str]]:
        return [{"role": "system", "content": self.system}] + self.messages
