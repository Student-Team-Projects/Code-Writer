from typing import List, Dict, Optional
import requests
import json
import socket
import time
from ..utils.prompt import Prompt
from . import budget, cache
from ..utils.exceptions import SolverException
from ..utils.logger import get_logger, pretty_display_code, pretty_print_message

try:
    import google.genai as genai
except ImportError:
    genai = None

logger = get_logger(__name__)
REQUEST_TIMEOUT = 1800  # seconds; local models and long reasoning (100k+ tokens) can take many minutes
# Providers that speak the OpenAI Chat Completions API: default base URL and display name
OPENAI_COMPATIBLE = {
    "openai": ("https://api.openai.com/v1", "OpenAI"),
    "mistral": ("https://api.mistral.ai/v1", "Mistral"),
    "deepseek": ("https://api.deepseek.com", "DeepSeek"),
    "groq": ("https://api.groq.com/openai/v1", "Groq"),
    "openrouter": ("https://openrouter.ai/api/v1", "OpenRouter"),
}
PROVIDERS = ("ollama", "gemini") + tuple(OPENAI_COMPATIBLE)

# Overloaded or rate-limited providers answer with these; the request is retried after a pause
RETRY_STATUS = {429, 500, 502, 503, 504}
RETRY_DELAYS = (10, 30, 60, 120)  # seconds before each retry


def _status_code(error: BaseException) -> Optional[int]:
    """HTTP status of a failed request, looking through chained exceptions (SDK errors, requests errors)."""
    while error is not None:
        for attr in ("status", "code", "status_code"):
            value = getattr(error, attr, None)
            if isinstance(value, int):
                return value
        response = getattr(error, "response", None)
        if response is not None and isinstance(getattr(response, "status_code", None), int):
            return response.status_code
        error = error.__cause__
    return None


def _is_transient(error: BaseException) -> bool:
    """Overload, rate limit or a network problem (DNS, refused or dropped connection, timeout)."""
    if _status_code(error) in RETRY_STATUS:
        return True
    while error is not None:
        # requests and httpx (used by google-genai) network errors; OSError covers DNS and socket errors
        if isinstance(error, (requests.exceptions.ConnectionError, requests.exceptions.Timeout, OSError)):
            return True
        if type(error).__module__.startswith("httpx") and type(error).__name__.endswith(("ConnectError", "TimeoutException", "ReadTimeout", "ConnectTimeout", "RemoteProtocolError", "ReadError")):
            return True
        error = error.__cause__ or error.__context__
    return False


def _never_sent(error: BaseException) -> bool:
    """No connection was made (no network, DNS failure, refused), so nothing can have been billed. A connection
    that drops later is different: the reply may have been generated."""
    while error is not None:
        if isinstance(error, (socket.gaierror, ConnectionRefusedError)) or type(error).__name__ in (
                "ConnectError", "ConnectTimeout", "NewConnectionError", "NameResolutionError", "ConnectTimeoutError"):
            return True
        error = error.__cause__ or error.__context__
    return False


class Client:
    def __init__(self, base_url: str, system: str, model: str, provider: str = "ollama", api_key: Optional[str] = None, stream: bool = False, num_ctx: int = 12288, think: bool = False, debug: bool = False,
                 cache_tag: str = "sample-1", options: Optional[Dict] = None):
        self.base_url = base_url
        self.provider = provider.lower()
        self.api_key = api_key
        self.system = system
        self.model_name = model
        self.debug = debug
        self.prompt = Prompt(system, model, num_ctx=num_ctx, stream=False, think=think)
        # Totals over the whole conversation; tokens are 0 when the provider does not report them
        # cache_hits: replies taken from the disk cache; their tokens are still counted, so cost figures
        # describe what the run would cost from scratch
        self.usage = {"requests": 0, "retries": 0, "cache_hits": 0, "input_tokens": 0, "output_tokens": 0}
        self.think = think
        # Extra request fields for OpenAI-compatible providers, e.g. {"max_tokens": 6000,
        # "reasoning_effort": "low"} to stay under Groq's free 8000 tokens per minute
        self.options = dict(options or {})
        self.cache_tag = cache_tag  # see core/cache.py: tells apart independent samples of the same prompt
        # Every exchange of this conversation, for transcript.json (see transcript())
        self.turns: List[Dict] = []
        self.next_reason: Optional[str] = None  # why the next message is sent (set by the caller)
        self._last_reasoning: Optional[str] = None
        
        if self.provider not in PROVIDERS:
            raise ValueError(f"Unsupported provider: {self.provider}. Choose one of: {', '.join(PROVIDERS)}.")
        
        if self.provider == "gemini":
            if not api_key:
                logger.warning("Gemini provider selected but no API key provided. Set model.api_key in codewriter.json.")
            elif not genai:
                logger.warning("google-genai package not installed. Install it with: pip install google-genai")
            # API key is passed directly to Client() when needed, no global configure needed

    def chat(self, message: str):
        self.prompt.register_user_message(message)
        payload = self.prompt.get_payload()
        logger.debug("Payload: %s", json.dumps(payload, indent=2))
        if self.debug:
            self._print_prompt()

        k = cache.key(self.provider, self.model_name, self.think, self.cache_tag, self.prompt.get_messages(),
                      {k: v for k, v in self.options.items() if k != "provider"})  # routing is not the question
        started = time.monotonic()
        reason, self.next_reason = self.next_reason, None
        hit = cache.load(k)
        if hit is not None:
            self.usage["cache_hits"] += 1
            self._count(hit.get("input_tokens"), hit.get("output_tokens"))
            self.prompt.register_assistant_message(hit["reply"])
            logger.info(f"💾 {self.provider} {self.model_name}: reply from cache ({self.cache_tag})")
            self._record(message, hit["reply"], hit.get("reasoning"), reason, hit.get("input_tokens"),
                         hit.get("output_tokens"), started, cached=True)
            return hit["reply"]

        for attempt, delay in enumerate(RETRY_DELAYS + (None,)):
            try:
                self.usage["requests"] += 1
                before = (self.usage["input_tokens"], self.usage["output_tokens"])
                self._last_reasoning = None
                reply = self._send(payload)
                tokens_in = self.usage["input_tokens"] - before[0]
                tokens_out = self.usage["output_tokens"] - before[1]
                cache.save(k, {"provider": self.provider, "model": self.model_name, "tag": self.cache_tag,
                               "reply": reply, "reasoning": self._last_reasoning, "input_tokens": tokens_in,
                               "output_tokens": tokens_out})
                self._record(message, reply, self._last_reasoning, reason, tokens_in, tokens_out, started,
                             cached=False)
                return reply
            except Exception as e:
                if delay is None or not _is_transient(e):
                    if isinstance(e, SolverException):
                        raise
                    raise SolverException(f"Request to {self.provider} failed: {e}") from e
                self.usage["retries"] += 1
                logger.warning(f"⏳ {self.provider} is unavailable ({_status_code(e) or type(e).__name__}); "
                               f"retry {attempt + 1}/{len(RETRY_DELAYS)} in {delay} s")
                time.sleep(delay)

    def _record(self, message, reply, reasoning, reason, tokens_in, tokens_out, started, cached):
        self.turns.append({"turn": len(self.turns) + 1, "reason": reason, "request": message,
                           "reasoning": reasoning, "reply": reply, "input_tokens": tokens_in,
                           "output_tokens": tokens_out, "seconds": round(time.monotonic() - started, 1),
                           "from_cache": cached})

    def transcript(self) -> Dict:
        """The whole conversation: what was sent, the model's reasoning (if the provider returns it), the reply,
        why each follow-up was sent, tokens and time. Replies from the cache keep the reasoning stored with them."""
        return {"provider": self.provider, "model": self.model_name, "tag": self.cache_tag,
                "options": self.options or None, "system": self.system, "usage": dict(self.usage),
                "turns": self.turns}

    def _send(self, payload: Dict) -> str:
        if self.provider == "ollama":
            return self._chat_ollama(payload)
        elif self.provider == "gemini":
            return self._chat_gemini(payload)
        elif self.provider in OPENAI_COMPATIBLE:
            return self._chat_openai(payload)

    def _count(self, input_tokens, output_tokens):
        self.usage["input_tokens"] += input_tokens or 0
        self.usage["output_tokens"] += output_tokens or 0

    def _print_prompt(self):
        """Print the system prompt (first request only) and the new user prompt being sent."""
        messages = self.prompt.get_messages()
        if len(messages) == 2:
            pretty_print_message("SYSTEM PROMPT", messages[0]["content"])
        total_chars = sum(len(m["content"]) for m in messages)
        title = f"PROMPT #{len(messages) // 2} → {self.provider} ({len(messages)} messages, {total_chars} chars in conversation)"
        pretty_print_message(title, messages[-1]["content"])

    def _chat_ollama(self, payload: Dict) -> str:
        """Chat with Ollama provider via local HTTP API."""
        logger.info(f"→ POST {self.base_url}/api/chat (Ollama)")
        response = requests.post(f"{self.base_url}/api/chat", json=payload, timeout=REQUEST_TIMEOUT)
        response.raise_for_status()

        result = response.json()
        result_text = result.get("message").get("content")
        self._last_reasoning = result.get("message").get("thinking") or None
        self._count(result.get("prompt_eval_count"), result.get("eval_count"))

        self.prompt.register_assistant_message(result_text)
        logger.info("Here is your generated code:")
        pretty_display_code(code=result_text, language="cpp", title="Generated Code")

        return result_text

    def _chat_openai(self, payload: Dict) -> str:
        """Chat via the OpenAI Chat Completions API (OpenAI, Mistral, DeepSeek)."""
        default_url, name = OPENAI_COMPATIBLE[self.provider]
        if not self.api_key:
            raise SolverException(f"{name} API key is required. Set model.api_key in codewriter.json.")

        url = f"{(self.base_url or default_url).rstrip('/')}/chat/completions"
        logger.info(f"→ POST {url} ({name} {self.model_name})")
        paid = self.provider == "openrouter" and not self.model_name.endswith(":free")
        if paid:
            api = (self.base_url or default_url).rstrip("/")
            reserved = budget.worst_case(payload["messages"], self.options)
            budget.reserve(api, self.api_key, reserved)
        cost = None  # unknown until the provider reports it
        try:
            response = requests.post(
                url,
                headers={"Authorization": f"Bearer {self.api_key}"},
                json={"model": self.model_name, "messages": payload["messages"], **self.options},
                timeout=REQUEST_TIMEOUT,
            )
            if not response.ok:
                cost = 0.0
            elif paid:
                cost = (response.json().get("usage") or {}).get("cost")
        except Exception as e:
            if _never_sent(e):
                cost = 0.0
            raise
        finally:
            if paid:
                budget.settle(self.api_key, reserved, cost)
        if not response.ok:
            # The body explains the problem (bad key, unknown model, quota); raise_for_status drops it
            error = SolverException(f"{name} API error {response.status_code}: {self._error_detail(response)}")
            error.status = response.status_code
            raise error

        body = response.json()
        message = body["choices"][0]["message"]
        result_text = message["content"] or ""
        self._last_reasoning = message.get("reasoning_content") or message.get("reasoning") or None
        usage = body.get("usage") or {}
        self._count(usage.get("prompt_tokens"), usage.get("completion_tokens"))

        self.prompt.register_assistant_message(result_text)
        logger.info("Here is your generated code:")
        pretty_display_code(code=result_text, language="cpp", title="Generated Code")

        return result_text

    @staticmethod
    def _error_detail(response) -> str:
        """Pull the error message out of an error response; providers nest it differently."""
        try:
            body = response.json()
        except ValueError:
            return response.text[:500]
        if isinstance(body, dict):
            error = body.get("error")
            if isinstance(error, dict) and error.get("message"):
                return error["message"]
            for key in ("message", "detail", "error"):
                if body.get(key):
                    return str(body[key])
        return response.text[:500]

    def _chat_gemini(self, payload: Dict) -> str:
        """Chat with Google Gemini API using the new google-genai SDK."""
        if not genai:
            raise RuntimeError("google-genai package is required for Gemini support. Install with: pip install google-genai")
        
        if not self.api_key:
            raise ValueError("Gemini API key is required. Set model.api_key in codewriter.json.")

        logger.info(f"→ Gemini {self.model_name}")
        guarded = "total_budget" in (self.options.get("provider") or {})
        config = {"system_instruction": self.system} if self.system else {}
        if guarded:
            config["max_output_tokens"] = budget.GEMINI_MAX_TOKENS
            reserved = budget.reserve_gemini(payload["messages"], self.options)
        cost = None  # unknown until the provider answers

        try:
            # Use the new google.genai API to create a client and send the message
            client = genai.Client(api_key=self.api_key)
            
            # Send the whole conversation so fix-up requests keep the task and previous code
            contents = [
                {"role": "model" if m["role"] == "assistant" else "user", "parts": [{"text": m["content"]}]}
                for m in payload.get("messages", [])
                if m["role"] != "system"
            ]

            response = client.models.generate_content(
                model=self.model_name,
                contents=contents,
                config=config or None
            )
            meta = getattr(response, "usage_metadata", None)
            if meta is not None:  # counted before the reply is checked: an empty reply is billed too
                # thoughts_token_count: thinking tokens are billed as output
                tokens = (meta.prompt_token_count or 0,
                          (meta.candidates_token_count or 0) + (getattr(meta, "thoughts_token_count", 0) or 0))
                self._count(*tokens)
                if guarded:
                    cost = budget.gemini_cost(self.options, *tokens)
            result_text = response.text
            if not result_text:
                raise SolverException("Gemini returned an empty response")

            self.prompt.register_assistant_message(result_text)
            logger.info("Here is your generated code:")
            pretty_display_code(code=result_text, language="cpp", title="Generated Code")

            return result_text
        except SolverException:
            raise
        except Exception as e:
            if cost is None and (_status_code(e) is not None or _never_sent(e)):
                cost = 0.0  # an error answer or no connection at all: nothing was generated
            raise SolverException(f"Gemini API error: {e}") from e
        finally:
            if guarded:
                budget.settle_gemini(reserved, cost)



