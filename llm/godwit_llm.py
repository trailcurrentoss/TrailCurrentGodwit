#!/usr/bin/env python3
"""Godwit's language model on the board's NPU (or CPU), behind a loopback
HTTP API.

The model runs through one of three runtimes, chosen by GODWIT_LLM_BACKEND:

  genie     Qualcomm Genie (libGenie.so) on the Dragon Q6A's Hexagon v68,
            with Radxa's compiled Llama 3.2 1B (the default)
  rkllm     Rockchip RKLLM (librkllmrt.so) on the RK3588 / RK3576 NPU of the
            Seeed reComputers, with a model converted by rkllm-toolkit
            (llm/rkllm/convert_model.py)
  llamacpp  llama.cpp's llama-server on the CPU, with a GGUF model, for the
            Raspberry Pi 5 and CM5, which have no NPU. This service starts it
            on a loopback port of its own. It answers what the HMI's phrase
            matching does not, so it only works while someone is asking.

GODWIT_LLM_TEMPLATE names the model's chat template: llama3 (the default)
or qwen3 (Qwen3 and Qwen3.5, answering without thinking).

The model is loaded once at start and stays resident, so a request costs
only its tokens.

The API is the Ollama-style one TrailCurrent Peregrine's genie_server.py
serves, which this file is adapted from:

  GET  /               {"status": "ok"} once the model is loaded
  POST /api/generate   {"system": str, "prompt": str} -> {"response": str, "done": true}
  POST /api/chat       {"messages": [{"role", "content"}], "prefill": str, "stop": [str]}
                       -> {"response": str, "done": true}

/api/chat takes example turns, starts the answer with prefill (returned as
part of the response), and ends it at the first stop string (kept). A 1B
model follows example turns far better than rules, and stopping at the end
of what is wanted keeps an answer to a second or two.

Both also take "max_tokens" (default MAX_NEW_TOKENS, at most
MAX_TOKENS_LIMIT) and "stream": true, which sends the answer as it is
written, one {"response": piece, "done": false} line at a time, then a
{"done": true} line (or {"error", "done": true}). Closing the connection
ends a streamed answer.

The HMI (hmi/src/llm.cpp) uses it to turn spoken requests into commands,
and to answer, streamed, whatever is not a command.
Standard library only; bound to 127.0.0.1.

Environment:
  GODWIT_LLM_BACKEND  genie, rkllm or llamacpp (default genie)
  GODWIT_LLM_TEMPLATE llama3 or qwen3 (default llama3)
  GENIE_DIR     the Genie model bundle (default /usr/share/godwit/llm)
  GENIE_CONFIG  its Genie dialog config (default <GENIE_DIR>/godwit-genie-config.json)
  RKLLM_MODEL   the .rkllm model (default /usr/share/godwit/llm/model.rkllm);
                empty turns the language model off: the service exits at
                once and the HMI uses its own phrase matching alone
  RKLLM_LIB     the RKLLM runtime (default librkllmrt.so, found by the loader)
  RKLLM_CONTEXT its context in tokens (default 2048, as convert_model.py makes it)
  RKLLM_DOMAIN  the NPU address space (IOMMU domain) the model is loaded into
                (default 0). The RK3588's NPU sees memory through 4 GB
                windows, one per domain: a second model loaded next to
                another needs its own (1), or the driver runs out of room
                ("failed to allocate IOVA")
  RKLLM_CONVERSE_MODEL  optional second .rkllm model for conversation: streamed
                requests (the HMI's answers) go to it, everything else
                (commands) stays on RKLLM_MODEL. Unset: one model for both
  RKLLM_CONVERSE_DOMAIN its NPU address space (default 1)
  GODWIT_LLM_CONVERSE_LABEL  its name in replies (default qwen3:4b-npu)
  LLAMA_SERVER  llama-server (default /usr/bin/llama-server)
  LLAMA_MODEL   the .gguf model (default /usr/share/godwit/llm/model.gguf);
                empty turns the language model off, as RKLLM_MODEL does
  LLAMA_PORT    llama-server's loopback port (default 11435)
  LLAMA_CONTEXT its context in tokens (default 2048)
  LLAMA_THREADS CPU threads it writes an answer with (default 3, which
                leaves a core to the HMI); LLAMA_THREADS_BATCH reads the
                prompt (default 3: the service is held to three cores, and
                a fourth thread there only slows the others)
  LLM_HOST, LLM_PORT  where to listen (default 127.0.0.1:11434)
"""

import ctypes
import http.client
import json
import os
import signal
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, HTTPServer

BACKEND = os.getenv("GODWIT_LLM_BACKEND", "genie")
TEMPLATE = os.getenv("GODWIT_LLM_TEMPLATE", "llama3")
GENIE_DIR = os.getenv("GENIE_DIR", "/usr/share/godwit/llm")
GENIE_LIB = os.path.join(GENIE_DIR, "libGenie.so")
GENIE_CONFIG = os.getenv("GENIE_CONFIG", os.path.join(GENIE_DIR, "godwit-genie-config.json"))
HOST = os.getenv("LLM_HOST", "127.0.0.1")
PORT = int(os.getenv("LLM_PORT", "11434"))
RKLLM_MODEL = os.getenv("RKLLM_MODEL", "/usr/share/godwit/llm/model.rkllm")
RKLLM_LIB = os.getenv("RKLLM_LIB", "librkllmrt.so")
MODEL_LABEL = os.getenv("GODWIT_LLM_LABEL", "llama3.2:1b-npu")
# New tokens for a request that does not ask for more: a spoken command is
# a few dozen at most, and this bounds a model that rambles instead of
# stopping. Picking the likeliest token each step.
MAX_NEW_TOKENS = 96
# The most a request may ask for ("max_tokens"), for a conversation's answer:
# a short story is 300-400 tokens. RKLLM is loaded with this as its limit and
# each request is held to its own. Genie keeps max-num-tokens from
# godwit-genie-config.json, so there a request gets at most that. Its context
# is what llm/rkllm/convert_model.py converts the model for.
MAX_TOKENS_LIMIT = 512
RKLLM_CONTEXT = int(os.getenv("RKLLM_CONTEXT", "2048"))
RKLLM_DOMAIN = int(os.getenv("RKLLM_DOMAIN", "0"))
RKLLM_CONVERSE_MODEL = os.getenv("RKLLM_CONVERSE_MODEL", "")
RKLLM_CONVERSE_DOMAIN = int(os.getenv("RKLLM_CONVERSE_DOMAIN", "1"))
CONVERSE_LABEL = os.getenv("GODWIT_LLM_CONVERSE_LABEL", "qwen3:4b-npu")
LLAMA_SERVER = os.getenv("LLAMA_SERVER", "/usr/bin/llama-server")
LLAMA_MODEL = os.getenv("LLAMA_MODEL", "/usr/share/godwit/llm/model.gguf")
LLAMA_PORT = int(os.getenv("LLAMA_PORT", "11435"))
LLAMA_CONTEXT = int(os.getenv("LLAMA_CONTEXT", "2048"))
LLAMA_THREADS = int(os.getenv("LLAMA_THREADS", "3"))
LLAMA_THREADS_BATCH = int(os.getenv("LLAMA_THREADS_BATCH", "3"))
# What the model runs on, for the log and GET /
DEVICE = "CPU" if BACKEND == "llamacpp" else "NPU"

# Genie C API (GenieCommon.h, GenieDialog.h)
GENIE_STATUS_SUCCESS = 0
# GenieDialog_SentenceCode_t for a whole query
_SENTENCE_COMPLETE = 0
# GenieDialog_query's status when the prompt does not fit the context
_STATUS_CONTEXT_FULL = 4
# GenieDialog_Action_t
_ACTION_ABORT = 1


def log(msg):
    print(f"[godwit-llm] {msg}", flush=True)


def build_prompt(system, user, prefill=""):
    """System and user text in the model's chat template."""
    return build_chat([{"role": "system", "content": system}, {"role": "user", "content": user}], prefill)


# Each template: what starts the text, one turn, and the start of the
# assistant's answer
TEMPLATES = {
    # Llama 3.x
    "llama3": ("<|begin_of_text|>",
               "<|start_header_id|>{role}<|end_header_id|>\n\n{content}<|eot_id|>",
               "<|start_header_id|>assistant<|end_header_id|>\n\n"),
    # Qwen3 / Qwen3.5 (ChatML). The empty think block is how Qwen3's own
    # template answers without thinking.
    "qwen3": ("",
               "<|im_start|>{role}\n{content}<|im_end|>\n",
               "<|im_start|>assistant\n<think>\n\n</think>\n\n"),
}


def build_chat(messages, prefill=""):
    """Turns in the model's chat template, then the assistant's answer begun
    with prefill"""
    start, turn, answer = TEMPLATES[TEMPLATE]
    parts = [start]
    for m in messages:
        role, content = m.get("role"), m.get("content", "")
        if role in ("system", "user", "assistant") and content:
            parts.append(turn.format(role=role, content=content))
    parts.append(answer + prefill)
    return "".join(parts)


class Genie:
    """libGenie.so with one GenieDialog kept loaded on the NPU."""

    # void (*)(const char *response, GenieDialog_SentenceCode_t code, const void *userData)
    _Callback = ctypes.CFUNCTYPE(None, ctypes.c_char_p, ctypes.c_int, ctypes.c_void_p)

    def __init__(self):
        L = self._lib = ctypes.CDLL(GENIE_LIB, mode=ctypes.RTLD_GLOBAL)
        handle_p = ctypes.POINTER(ctypes.c_void_p)
        for name, args in (
            ("GenieDialogConfig_createFromJson", [ctypes.c_char_p, handle_p]),
            ("GenieDialogConfig_free", [ctypes.c_void_p]),
            ("GenieDialog_create", [ctypes.c_void_p, handle_p]),
            ("GenieDialog_free", [ctypes.c_void_p]),
            ("GenieDialog_reset", [ctypes.c_void_p]),
            ("GenieDialog_query", [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int,
                                   self._Callback, ctypes.c_void_p]),
            ("GenieDialog_signal", [ctypes.c_void_p, ctypes.c_int]),
        ):
            fn = getattr(L, name)
            fn.restype = ctypes.c_int
            fn.argtypes = args
        L.Genie_getApiMajorVersion.restype = ctypes.c_uint32
        L.Genie_getApiMinorVersion.restype = ctypes.c_uint32
        self.version = f"{L.Genie_getApiMajorVersion()}.{L.Genie_getApiMinorVersion()}"

        self._config = ctypes.c_void_p()
        self._dialog = ctypes.c_void_p()
        self._lock = threading.Lock()
        with open(GENIE_CONFIG) as f:
            cfg = f.read()
        # The config names the model files relative to the bundle
        prev = os.getcwd()
        os.chdir(GENIE_DIR)
        try:
            self._check(L.GenieDialogConfig_createFromJson(cfg.encode(), ctypes.byref(self._config)),
                        "GenieDialogConfig_createFromJson")
            self._check(L.GenieDialog_create(self._config, ctypes.byref(self._dialog)),
                        "GenieDialog_create")
        finally:
            os.chdir(prev)

    @staticmethod
    def _check(status, what):
        if status != GENIE_STATUS_SUCCESS:
            raise RuntimeError(f"{what} failed: status={status}")

    def generate(self, prompt, stop=(), max_tokens=MAX_NEW_TOKENS, on_text=None):
        """The answer to one prompt, ended at the first stop string (kept) or
        after max_tokens pieces. on_text(piece) gets each piece as it is
        written and returns False to end the answer there. One query at a
        time on the NPU; Genie calls back with the text from inside
        GenieDialog_query, and a stop aborts the query from another thread,
        as Genie expects."""
        chunks = []
        aborted = threading.Event()

        def abort():
            if not aborted.is_set():
                aborted.set()
                threading.Thread(target=self._lib.GenieDialog_signal,
                                 args=(self._dialog, _ACTION_ABORT), daemon=True).start()

        def on_piece(text, _code, _user):
            if not text or aborted.is_set():
                return
            piece = text.decode("utf-8", errors="replace")
            chunks.append(piece)
            if on_text is not None and on_text(piece) is False:
                abort()
            elif stop and any(s in "".join(chunks) for s in stop):
                abort()
            elif len(chunks) >= max_tokens:
                abort()

        callback = self._Callback(on_piece)
        with self._lock:
            self._lib.GenieDialog_reset(self._dialog)
            status = self._lib.GenieDialog_query(self._dialog, prompt.encode("utf-8"),
                                                 _SENTENCE_COMPLETE, callback, None)
        if status == _STATUS_CONTEXT_FULL:
            raise OverflowError("prompt does not fit the context")
        if not aborted.is_set():
            self._check(status, "GenieDialog_query")
        text = "".join(chunks)
        for s in stop:
            at = text.find(s)
            if at >= 0:
                text = text[:at + len(s)]
        return text.strip()

    def close(self):
        """Free the model on the NPU. Without this the kernel keeps the
        model's DMA buffers (1.7 GB) after the process ends, until reboot."""
        with self._lock:
            if self._dialog:
                self._lib.GenieDialog_free(self._dialog)
                self._dialog = ctypes.c_void_p()
            if self._config:
                self._lib.GenieDialogConfig_free(self._config)
                self._config = ctypes.c_void_p()


class _RkllmExtendParam(ctypes.Structure):
    _fields_ = [
        ("base_domain_id", ctypes.c_int32),
        ("embed_flash", ctypes.c_int8),
        ("enabled_cpus_num", ctypes.c_int8),
        ("enabled_cpus_mask", ctypes.c_uint32),
        ("n_batch", ctypes.c_uint8),
        ("use_cross_attn", ctypes.c_int8),
        ("reserved", ctypes.c_uint8 * 104),
    ]


class _RkllmParam(ctypes.Structure):
    _fields_ = [
        ("model_path", ctypes.c_char_p),
        ("max_context_len", ctypes.c_int32),
        ("max_new_tokens", ctypes.c_int32),
        ("top_k", ctypes.c_int32),
        ("n_keep", ctypes.c_int32),
        ("top_p", ctypes.c_float),
        ("temperature", ctypes.c_float),
        ("repeat_penalty", ctypes.c_float),
        ("frequency_penalty", ctypes.c_float),
        ("presence_penalty", ctypes.c_float),
        ("mirostat", ctypes.c_int32),
        ("mirostat_tau", ctypes.c_float),
        ("mirostat_eta", ctypes.c_float),
        ("skip_special_token", ctypes.c_bool),
        ("ignore_eos_token", ctypes.c_bool),
        ("is_async", ctypes.c_bool),
        ("extend_param", _RkllmExtendParam),
    ]


class _RkllmImage(ctypes.Structure):
    _fields_ = [("image_embed", ctypes.c_void_p), ("n_image_tokens", ctypes.c_size_t),
                ("n_image", ctypes.c_size_t), ("image_start", ctypes.c_char_p),
                ("image_end", ctypes.c_char_p), ("image_content", ctypes.c_char_p),
                ("image_width", ctypes.c_size_t), ("image_height", ctypes.c_size_t)]


class _RkllmVideo(ctypes.Structure):
    _fields_ = [("video_embed", ctypes.c_void_p), ("n_frame_tokens", ctypes.c_size_t),
                ("n_frame_per_video", ctypes.c_size_t), ("n_video", ctypes.c_size_t),
                ("video_start", ctypes.c_char_p), ("video_end", ctypes.c_char_p),
                ("video_content", ctypes.c_char_p), ("frame_width", ctypes.c_size_t),
                ("frame_height", ctypes.c_size_t)]


class _RkllmAudio(ctypes.Structure):
    _fields_ = [("audio_embed", ctypes.c_void_p), ("n_audio_tokens", ctypes.c_size_t),
                ("n_audio", ctypes.c_size_t), ("audio_start", ctypes.c_char_p),
                ("audio_end", ctypes.c_char_p), ("audio_content", ctypes.c_char_p)]


class _RkllmMultiModalInput(ctypes.Structure):
    _fields_ = [("prompt", ctypes.c_char_p), ("image", _RkllmImage),
                ("video", _RkllmVideo), ("audio", _RkllmAudio)]


class _RkllmTokenInput(ctypes.Structure):
    _fields_ = [("input_ids", ctypes.c_void_p), ("n_tokens", ctypes.c_size_t)]


class _RkllmInputUnion(ctypes.Union):
    _fields_ = [("prompt_input", ctypes.c_char_p),
                ("embed_input", _RkllmTokenInput),  # same layout: pointer, size_t
                ("token_input", _RkllmTokenInput),
                ("multimodal_input", _RkllmMultiModalInput)]


class _RkllmInput(ctypes.Structure):
    _anonymous_ = ("u",)
    _fields_ = [("role", ctypes.c_char_p), ("enable_thinking", ctypes.c_bool),
                ("input_type", ctypes.c_int), ("u", _RkllmInputUnion)]


class _RkllmInferParam(ctypes.Structure):
    _fields_ = [("mode", ctypes.c_int), ("lora_params", ctypes.c_void_p),
                ("prompt_cache_params", ctypes.c_void_p), ("sampling_params", ctypes.c_void_p),
                ("keep_history", ctypes.c_int), ("max_new_tokens", ctypes.c_int32)]


class _RkllmHidden(ctypes.Structure):
    _fields_ = [("hidden_states", ctypes.c_void_p), ("embd_size", ctypes.c_int),
                ("num_tokens", ctypes.c_int)]


class _RkllmPerf(ctypes.Structure):
    _fields_ = [("prefill_time_ms", ctypes.c_float), ("prefill_tokens", ctypes.c_int),
                ("generate_time_ms", ctypes.c_float), ("generate_tokens", ctypes.c_int),
                ("memory_usage_mb", ctypes.c_float)]


class _RkllmResult(ctypes.Structure):
    _fields_ = [("text", ctypes.c_char_p), ("token_id", ctypes.c_int32),
                ("last_hidden_layer", _RkllmHidden), ("logits", _RkllmHidden),
                ("perf", _RkllmPerf)]


class _RkllmCallbacks(ctypes.Structure):
    _fields_ = [("result_callback", ctypes.c_void_p), ("result_userdata", ctypes.c_void_p),
                ("tokenizer_callback", ctypes.c_void_p), ("tokenizer_userdata", ctypes.c_void_p),
                ("embed_callback", ctypes.c_void_p), ("embed_userdata", ctypes.c_void_p)]


class Rkllm:
    """librkllmrt.so (RKLLM 1.3, rkllm.h) with one model kept loaded on the
    Rockchip NPU. Same interface as Genie."""

    # int (*)(RKLLMResult *result, void *userdata, LLMCallState state)
    _Callback = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.POINTER(_RkllmResult), ctypes.c_void_p, ctypes.c_int)
    _RUN_NORMAL, _RUN_WAITING, _RUN_FINISH, _RUN_ERROR = 0, 1, 2, 3
    _INPUT_PROMPT = 0
    _INFER_GENERATE = 0
    # One query at a time on the NPU, whichever model it is for
    _npu_lock = threading.Lock()

    def __init__(self, model_path=None, domain=None):
        L = self._lib = ctypes.CDLL(RKLLM_LIB, mode=ctypes.RTLD_GLOBAL)
        L.rkllm_createDefaultParam.restype = _RkllmParam
        L.rkllm_createDefaultParam.argtypes = []
        for name, args in (
            ("rkllm_init", [ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(_RkllmParam),
                            ctypes.POINTER(_RkllmCallbacks)]),
            ("rkllm_destroy", [ctypes.c_void_p]),
            ("rkllm_run", [ctypes.c_void_p, ctypes.POINTER(_RkllmInput),
                           ctypes.POINTER(_RkllmInferParam), ctypes.c_void_p]),
            ("rkllm_abort", [ctypes.c_void_p]),
            ("rkllm_set_chat_template", [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_char_p,
                                         ctypes.c_char_p]),
        ):
            fn = getattr(L, name)
            fn.restype = ctypes.c_int
            fn.argtypes = args
        self.version = "rkllm"
        self._lock = Rkllm._npu_lock
        self._handle = ctypes.c_void_p()
        # Set per query: where the callback puts the text, the stops, how
        # many tokens it may write and who hears each piece as it comes
        self._chunks = []
        self._stop = ()
        self._max_tokens = MAX_NEW_TOKENS
        self._on_text = None
        self._aborted = threading.Event()
        self._failed = False
        # Kept referenced for as long as the runtime may call it
        self._cb = self._Callback(self._on_result)

        param = L.rkllm_createDefaultParam()
        self._model_path = (model_path or RKLLM_MODEL).encode()
        param.model_path = self._model_path
        param.max_context_len = RKLLM_CONTEXT
        param.max_new_tokens = MAX_TOKENS_LIMIT
        param.top_k = 1
        param.top_p = 0.95
        param.temperature = 0.8
        param.skip_special_token = True
        param.is_async = False
        param.extend_param.base_domain_id = RKLLM_DOMAIN if domain is None else domain
        callbacks = _RkllmCallbacks()
        callbacks.result_callback = ctypes.cast(self._cb, ctypes.c_void_p)
        status = L.rkllm_init(ctypes.byref(self._handle), ctypes.byref(param), ctypes.byref(callbacks))
        if status != 0:
            raise RuntimeError(f"rkllm_init failed: status={status}")
        # build_chat writes the model's template itself: no template of the
        # runtime's around it
        L.rkllm_set_chat_template(self._handle, b"", b"", b"")

    def _abort(self):
        if not self._aborted.is_set():
            self._aborted.set()
            threading.Thread(target=self._lib.rkllm_abort, args=(self._handle,), daemon=True).start()

    def _on_result(self, result, _user, state):
        if state == self._RUN_ERROR:
            self._failed = True
        elif state == self._RUN_NORMAL and result and result.contents.text and not self._aborted.is_set():
            # One token per call
            piece = result.contents.text.decode("utf-8", errors="replace")
            self._chunks.append(piece)
            if self._on_text is not None and self._on_text(piece) is False:
                self._abort()
            elif self._stop and any(s in "".join(self._chunks) for s in self._stop):
                self._abort()
            elif len(self._chunks) >= self._max_tokens:
                self._abort()
        return 0

    def generate(self, prompt, stop=(), max_tokens=MAX_NEW_TOKENS, on_text=None):
        """The answer to one prompt, ended at the first stop string (kept) or
        after max_tokens tokens. on_text(piece) gets each token's text as it
        is written and returns False to end the answer there. One query at a
        time on the NPU; rkllm_run calls back with the text from inside the
        call, and a stop aborts it from another thread."""
        with self._lock:
            self._chunks, self._stop = [], tuple(stop)
            self._max_tokens, self._on_text = max_tokens, on_text
            self._aborted.clear()
            self._failed = False
            prompt_bytes = prompt.encode("utf-8")
            inp = _RkllmInput()
            inp.role = b"user"
            inp.enable_thinking = False
            inp.input_type = self._INPUT_PROMPT
            inp.prompt_input = prompt_bytes
            infer = _RkllmInferParam()
            infer.mode = self._INFER_GENERATE
            # Every request stands alone
            infer.keep_history = 0
            status = self._lib.rkllm_run(self._handle, ctypes.byref(inp), ctypes.byref(infer), None)
            text = "".join(self._chunks)
            self._on_text = None
        if (status != 0 or self._failed) and not self._aborted.is_set():
            raise RuntimeError(f"rkllm_run failed: status={status}")
        for s in stop:
            at = text.find(s)
            if at >= 0:
                text = text[:at + len(s)]
        return text.strip()

    def close(self):
        """Free the model on the NPU"""
        with self._lock:
            if self._handle:
                self._lib.rkllm_destroy(self._handle)
                self._handle = ctypes.c_void_p()


class LlamaCpp:
    """llama.cpp's llama-server on the CPU, started here on its own loopback
    port with the model loaded, and kept running. Same interface as Genie.
    Each request reuses whatever its prompt shares with the one before
    (cache_prompt), so the command examples are read once."""

    def __init__(self):
        self.version = "llama.cpp"
        self._lock = threading.Lock()
        self._proc = subprocess.Popen(
            [LLAMA_SERVER, "--model", LLAMA_MODEL, "--host", "127.0.0.1", "--port", str(LLAMA_PORT),
             "--ctx-size", str(LLAMA_CONTEXT), "--parallel", "1",
             "--threads", str(LLAMA_THREADS), "--threads-batch", str(LLAMA_THREADS_BATCH)],
            stdin=subprocess.DEVNULL)
        # 503 while it loads the model, 200 once it is ready
        deadline = time.monotonic() + 300
        while True:
            if self._proc.poll() is not None:
                raise RuntimeError(f"llama-server exited with {self._proc.returncode}")
            if time.monotonic() > deadline:
                self.close()
                raise RuntimeError("llama-server did not load the model in 300 s")
            try:
                conn = http.client.HTTPConnection("127.0.0.1", LLAMA_PORT, timeout=5)
                conn.request("GET", "/health")
                if conn.getresponse().status == 200:
                    conn.close()
                    break
                conn.close()
            except OSError:
                pass
            time.sleep(0.5)

    def generate(self, prompt, stop=(), max_tokens=MAX_NEW_TOKENS, on_text=None):
        """The answer to one prompt, ended at the first stop string (kept) or
        after max_tokens tokens. on_text(piece) gets the text as it is written
        and returns False to end the answer there: closing the connection
        stops llama-server writing it. One query at a time."""
        body = {"prompt": prompt, "n_predict": max_tokens, "stop": list(stop), "stream": True,
                "cache_prompt": True, "temperature": 0, "top_k": 1}
        chunks, ended = [], False
        with self._lock:
            conn = http.client.HTTPConnection("127.0.0.1", LLAMA_PORT, timeout=120)
            try:
                conn.request("POST", "/completion", json.dumps(body), {"Content-Type": "application/json"})
                resp = conn.getresponse()
                if resp.status != 200:
                    detail = resp.read(300).decode("utf-8", errors="replace")
                    if "context" in detail:
                        raise OverflowError(f"the prompt does not fit the context: {detail}")
                    raise RuntimeError(f"llama-server answered {resp.status}: {detail}")
                # Server-sent events: one "data: {...}" line per piece
                for line in resp:
                    if not line.startswith(b"data:"):
                        continue
                    data = json.loads(line[5:])
                    piece = data.get("content", "")
                    # The stop string ends the answer and is kept, as the
                    # NPU backends keep it
                    if data.get("stop") and data.get("stopping_word"):
                        piece += data["stopping_word"]
                    if piece:
                        chunks.append(piece)
                        if on_text is not None and on_text(piece) is False:
                            ended = True
                            break
                    if data.get("stop"):
                        break
            except (OSError, ValueError) as e:
                if not ended:
                    raise RuntimeError(f"llama-server: {e!r}") from e
            finally:
                conn.close()
        return "".join(chunks).strip()

    def close(self):
        """Stop llama-server, which frees the model"""
        if self._proc.poll() is None:
            self._proc.terminate()
            try:
                self._proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                self._proc.kill()


BACKENDS = {"genie": Genie, "rkllm": Rkllm, "llamacpp": LlamaCpp}

genie = None
# The conversation model when RKLLM_CONVERSE_MODEL is set and loaded; streamed
# requests use it, and fall back to genie without it
converse = None


class Handler(BaseHTTPRequestHandler):
    def _reply(self, code, body):
        payload = json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        if self.path != "/":
            self.send_error(404)
        elif genie is None:
            self._reply(503, {"status": "loading"})
        else:
            self._reply(200, {"status": "ok", "backend": DEVICE.lower(), "runtime": BACKEND, BACKEND: genie.version})

    def do_POST(self):
        if self.path not in ("/api/generate", "/api/chat"):
            self.send_error(404)
            return
        if genie is None:
            self._reply(503, {"error": "the model is still loading"})
            return
        length = int(self.headers.get("Content-Length", 0))
        try:
            body = json.loads(self.rfile.read(length)) if length else {}
        except json.JSONDecodeError:
            self.send_error(400, "not JSON")
            return
        prefill = str(body.get("prefill", ""))
        stop = [str(s) for s in body.get("stop", []) if s]
        try:
            max_tokens = max(1, min(int(body.get("max_tokens", MAX_NEW_TOKENS)), MAX_TOKENS_LIMIT))
        except (TypeError, ValueError):
            self.send_error(400, "max_tokens is not a number")
            return
        if self.path == "/api/chat":
            messages = body.get("messages")
            if not isinstance(messages, list) or not messages:
                self.send_error(400, "missing messages")
                return
            prompt = build_chat(messages, prefill)
        else:
            if not body.get("prompt"):
                self.send_error(400, "missing prompt")
                return
            prompt = build_prompt(body.get("system", ""), body["prompt"], prefill)
        if body.get("stream"):
            self._stream(prompt, prefill, stop, max_tokens)
            return
        start = time.monotonic()
        try:
            text = prefill + genie.generate(prompt, stop, max_tokens)
        except OverflowError as e:
            self._reply(413, {"error": str(e)})
            return
        except RuntimeError as e:
            log(f"generate failed: {e}")
            self._reply(500, {"error": str(e)})
            return
        took = time.monotonic() - start
        log(f"answered in {took:.2f}s: {text[:120]!r}")
        self._reply(200, {"model": MODEL_LABEL, "response": text, "done": True,
                          "total_duration": int(took * 1e9)})

    def _stream(self, prompt, prefill, stop, max_tokens):
        """The answer as it is written, one JSON object per line, ending with
        one whose done is true. A client that goes away ends the answer, so
        the NPU is free for the next request at once."""
        self.send_response(200)
        self.send_header("Content-Type", "application/x-ndjson")
        self.send_header("Connection", "close")
        self.end_headers()
        self.close_connection = True

        def send(obj):
            try:
                self.wfile.write(json.dumps(obj).encode() + b"\n")
                self.wfile.flush()
                return True
            except OSError:
                return False

        gone = threading.Event()
        # Conversation goes to the conversation model when there is one
        model = converse or genie
        label = CONVERSE_LABEL if converse else MODEL_LABEL

        def on_text(piece):
            if gone.is_set() or not send({"model": label, "response": piece, "done": False}):
                gone.set()
                return False
            return True

        start = time.monotonic()
        if prefill and not on_text(prefill):
            return
        try:
            text = model.generate(prompt, stop, max_tokens, on_text)
        except (OverflowError, RuntimeError) as e:
            log(f"generate failed: {e}")
            send({"error": str(e), "done": True})
            return
        took = time.monotonic() - start
        if gone.is_set():
            log(f"stopped after {took:.2f}s: the client went away")
            return
        log(f"streamed in {took:.2f}s: {len(text)} characters ({label})")
        send({"model": label, "response": "", "done": True, "total_duration": int(took * 1e9)})

    def log_message(self, fmt, *args):
        pass


class Server(HTTPServer):
    allow_reuse_address = True


def main():
    global genie, converse
    # systemd stops the service with SIGTERM: free the model first (close())
    stop = threading.Event()
    for sig in (signal.SIGTERM, signal.SIGINT):
        signal.signal(sig, lambda *_: stop.set())
    # Reachable at once; GET / says "loading" until the model is on the NPU
    server = Server((HOST, PORT), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    if BACKEND not in BACKENDS or TEMPLATE not in TEMPLATES:
        log(f"unknown GODWIT_LLM_BACKEND {BACKEND!r} or GODWIT_LLM_TEMPLATE {TEMPLATE!r}; "
            f"expected one of {sorted(BACKENDS)} and {sorted(TEMPLATES)}")
        server.shutdown()
        sys.exit(1)
    if (BACKEND == "rkllm" and not RKLLM_MODEL) or (BACKEND == "llamacpp" and not LLAMA_MODEL):
        log("RKLLM_MODEL or LLAMA_MODEL is empty: the language model is turned off")
        server.shutdown()
        return
    model_path = {"rkllm": RKLLM_MODEL, "llamacpp": LLAMA_MODEL}.get(BACKEND, GENIE_DIR)
    log(f"listening on {HOST}:{PORT}, loading {model_path} with {BACKEND}")
    start = time.monotonic()
    g = None
    try:
        g = BACKENDS[BACKEND]()
        g.generate(build_prompt("Reply with one word.", "hi"))
    except Exception as e:
        log(f"cannot load the model: {e!r}")
        if g is not None:
            g.close()
        server.shutdown()
        sys.exit(1)
    genie = g
    log(f"ready on the {DEVICE} ({BACKEND} {g.version}) after {time.monotonic() - start:.1f}s")
    # Commands work from here; the conversation model loads behind them
    if BACKEND == "rkllm" and RKLLM_CONVERSE_MODEL:
        start = time.monotonic()
        c = None
        try:
            c = Rkllm(RKLLM_CONVERSE_MODEL, RKLLM_CONVERSE_DOMAIN)
            c.generate(build_prompt("Reply with one word.", "hi"))
            converse = c
            log(f"conversation model {RKLLM_CONVERSE_MODEL} ready (NPU domain "
                f"{RKLLM_CONVERSE_DOMAIN}) after {time.monotonic() - start:.1f}s")
        except Exception as e:
            log(f"cannot load the conversation model, answering with the command model: {e!r}")
            if c is not None:
                c.close()
    stop.wait()
    log(f"stopping: freeing the model on the {DEVICE}")
    server.shutdown()
    if converse is not None:
        converse.close()
    genie.close()


if __name__ == "__main__":
    main()
