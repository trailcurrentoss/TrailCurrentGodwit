# godwit-llm

The voice assistant's language model. When you say something the HMI's own
phrases do not cover, the HMI (`hmi/src/llm.*`) passes your words to this
service, and the model turns them into one of the HMI's commands, written as
JSON. When it is no command (a question, "tell me a bedtime story"), the HMI
asks the model again, this time to answer, and speaks the answer a sentence at
a time as it is written. Nothing leaves the head unit. Where the board has an
NPU (the part of the chip built for AI) the model runs there, not on the
processor's cores; the Raspberry Pi has none, so it runs on the CPU.

| Board | Model | NPU and runtime |
|---|---|---|
| Radxa Dragon Q6A | Llama 3.2 1B | Qualcomm Hexagon, through Qualcomm Genie |
| Seeed reComputer RK3588 and RK3576 | Qwen3 1.7B for commands; Qwen3 4B for questions on the RK3588 by default. Chosen per build or per box ([Choosing the models](../os/boards/recomputer-rk/README.md#choosing-the-models-and-how-much-memory-to-buy)) | Rockchip NPU, through Rockchip RKLLM (see [Rockchip NPU](#rockchip-npu-rkllm)) |
| Raspberry Pi 5 and CM5 | Qwen3 1.7B, 4-bit (Q4_0) | No NPU: three of the four CPU cores, through llama.cpp (see [Raspberry Pi](#raspberry-pi-cpu-llamacpp)) |

`godwit_llm.py` is adapted from TrailCurrent Peregrine's `genie_server.py` and
serves the same Ollama-style API on `127.0.0.1:11434`:

```
GET  /               {"status": "ok"} once the model is loaded (503 while it loads)
POST /api/generate   {"system": "...", "prompt": "..."}  ->  {"response": "...", "done": true}
POST /api/chat       {"messages": [{"role", "content"}], "prefill": "...", "stop": ["..."]}
                     ->  {"response": "...", "done": true}
```

Both POSTs also take:

- `"max_tokens"`: how many tokens the answer may have. 96 if left out, at
  most 512 (`MAX_TOKENS_LIMIT`).
- `"stream": true`: the answer comes as it is written, one
  `{"response": "<piece>", "done": false}` line per token, then a
  `{"done": true}` line (or `{"error": "...", "done": true}`). Closing the
  connection stops the model, so the NPU is free for the next request at once.

It loads the NPU runtime once with ctypes (`libGenie.so` on the Q6A,
`librkllmrt.so` on the reComputers) and keeps the model in memory, so a
request costs only its own words. Standard library only. It serves one
request at a time; others wait their turn.

### Commands

A 1B model given rules alone rambles: it wraps the JSON in explanations and
runs to the token limit, about 10 s a request. Given example turns whose
answers are bare JSON, with its answer begun as `{"action":"` and stopped at
the first `}` (`GenieDialog_signal` or `rkllm_abort` stops the model), it
answers in 1 to 3 s. The model itself still misreads some requests, so the HMI
checks every answer and its patterns take the common phrasings first.

The examples make a long prompt, about 600 tokens, and they are the same every
time. RKLLM keeps its work on the last prompt it read, and reuses it for a new
prompt that starts the same way, so only the driver's words cost anything. A
conversation's prompt replaces that work, so the HMI reads the examples again
(`Llm::warmCommands()`, one token of answer) when the model comes up and after
every conversation, while the answer is still being spoken. With a separate
question model (below) a conversation no longer replaces it, so the warm-up
just finds the examples already read. That is the
difference between 7-8 s and 0.6-1.2 s for a command on the RK3576, and
between 3.7 s and 0.5-1.4 s on the RK3588.

### Conversation

What is no command the HMI sends with `"stream": true` and `"max_tokens": 400`
(a short story is 300-400 tokens), a system prompt for an answer that is read
aloud (plain sentences, two or three unless asked for more, no lists or
markdown, and that it is offline, so it can't know news, weather or prices),
the date and time, and the last three exchanges if the last was under three
minutes ago, so a follow-up question makes sense. The HMI splits the stream
into sentences, takes out any markdown and list numbers, and queues each
sentence for Piper as soon as it ends, so the voice starts after the first
sentence instead of the whole answer. Cancel or "Hey Peregrine" stops it.

Starting the voice sooner, on the first clause or on whatever words were
written just before the voice ran dry, was tried on 6 Dec 2026 and taken
out: Qwen3 4B writes at about the speed Piper speaks (14-19 characters a
second against about 14), so the voice caught up with it, and the answer came
out in awkward pauses or fragments. Whole sentences sound natural.

### Two models: commands and questions

On the Rockchip boards the service can hold two models at once. Set
`RKLLM_CONVERSE_MODEL` and it loads that one as well, after the command model
(so commands work first), and sends every streamed request, which is what the
HMI's conversation uses, to it. Commands, which are not streamed, stay on
`RKLLM_MODEL`. If the second model fails to load, questions fall back to the
command model and the log says so.

The RK3588's NPU reaches memory through 4 GB address windows (IOMMU domains),
one per model by default in domain 0. Two models of 2.4 and 4.8 GB don't fit
one window: the driver logs `RKNPU: failed to allocate IOVA: -12` and the
runtime `failed to malloc npu memory`. `RKLLM_CONVERSE_DOMAIN` (default 1)
puts the question model in its own window; `RKLLM_DOMAIN` sets the command
model's (default 0). Only one request runs on the NPU at a time, whichever
model it is for.

| Setting | What it does |
|---|---|
| `RKLLM_MODEL` | The command model. Empty turns the language model off: the service says so and exits, and the HMI uses its own phrases alone. |
| `RKLLM_CONVERSE_MODEL` | The question model. Unset or empty: the command model answers questions too. |
| `RKLLM_DOMAIN`, `RKLLM_CONVERSE_DOMAIN` | Their NPU address windows (0 and 1) |
| `GODWIT_LLM_LABEL`, `GODWIT_LLM_CONVERSE_LABEL` | Their names in replies and the log |

On the reComputers `godwit-llm.service` takes these from
`/usr/share/godwit/llm/models.env` (written by `godwit-llm-model` from the
build's settings) and then `/data/llm/models.env` (a box's own choice, which
wins). How to choose and deploy models, with or without rebuilding, is in
[Choosing the models](../os/boards/recomputer-rk/README.md#choosing-the-models-and-how-much-memory-to-buy).

The model knows only what it learnt in training. It can be wrong, more often
the smaller the format (see [the two NPUs](#the-two-rockchip-npus)).

## On the Dragon Q6A

| Path | From |
|---|---|
| `/usr/libexec/godwit-llm/godwit_llm.py`, `godwit-llm.service` | `godwit-llm` recipe (`os/boards/dragon-q6a/meta-dragon-q6a/dynamic-layers/godwit/recipes-godwit/godwit-llm`) |
| `/usr/share/godwit/llm/godwit-genie-config.json`, `htp_backend_ext_config.json` | This folder: Genie's settings |
| `/usr/share/godwit/llm/` (model, tokenizer, Genie and QNN libraries) | `llama32-1b-genie` recipe: Radxa's [Llama3.2-1B-1024-qairt-v68](https://www.modelscope.cn/models/radxa/Llama3.2-1B-1024-qairt-v68), pinned to one revision |
| `libcdsprpc.so`, `/dev/fastrpc-cdsp` access (group `fastrpc`) | `fastrpc` recipe |
| `/usr/share/qcom/qcs6490/radxa/dragon-q6a/dsp/cdsp/` (`fastrpc_shell_3` and the DSP's libraries), `/usr/share/qcom/conf.d/radxa-dragon-q6a.yaml` | `dragon-q6a-firmware-cdsp` |

The compute DSP itself (`cdsp.mbn`) comes from linux-firmware and is started by
the kernel (`remoteproc`), as the Q6A's device tree asks.

The service runs as `godwit-llm` in the `fastrpc` group, below the HMI's CPU
priority. Logs: `journalctl -u godwit-llm`. To check the NPU by hand:

```sh
cat /sys/class/remoteproc/*/name /sys/class/remoteproc/*/state   # cdsp running
curl -s 127.0.0.1:11434/
curl -s 127.0.0.1:11434/api/generate -d '{"prompt":"Say hi"}'
```

## Genie settings

`godwit-genie-config.json` is the bundle's `htp-model-config-llama32-1b-gqa.json`
with Peregrine's tuning (no busy polling, so the host threads sit idle between
requests; the balanced performance profile, so the NPU is not held at full clock)
and answers capped at 96 tokens, plenty for a one-line command. The context is
the bundle's 1024 tokens; the HMI's prompt and examples use about 550 of them.

That cap still holds for conversation answers on the Q6A: Genie takes its
limit from this file, so a request's `max_tokens` can only lower it. A spoken
answer there stops at about 70 words. Streaming through Genie is written but
not yet tried on the board.

Loading takes 2 to 6 s. The model sits in DMA buffers shared with the DSP
(1.7 GB), which are not counted in any process's memory; check them with
`grep '^Total' /sys/kernel/debug/dma_buf/bufinfo`. The service frees them when
it stops (SIGTERM). A process that dies without freeing them leaves them held
by the kernel until reboot, and with two such copies the board runs out of
memory and the kernel kills Photon. So the unit allows only three restarts in
ten minutes, and gives a stop 30 s to free the model before SIGKILL.

## Licences (Dragon Q6A)

The model is under the Llama 3.2 Community License ("Built with Llama"; Settings >
System > About & Legal carries the licence text). Genie and the QNN libraries are
Qualcomm's, in binary form under Qualcomm's licence. Neither is open source, so
the recipes mark them `CLOSED`.

## Rockchip NPU (RKLLM)

On the reComputer RK3588 and RK3576 the same server runs with
`GODWIT_LLM_BACKEND=rkllm`. The `Rkllm` class loads Rockchip's runtime,
`librkllmrt.so` from the 1.3.1 release (`rkllm-runtime`), through ctypes. Its
structures copy that release's `rkllm.h` field for field, and their sizes were
checked against the compiled header.

### The model: Qwen3 1.7B

The Q6A's Llama 3.2 1B comes in a form made for Qualcomm's NPU only, so it
cannot run here. Rockchip's NPU needs a model converted by Rockchip's own
tool, and **Qwen3 1.7B** (Apache-2.0) was chosen: RKLLM supports it, it is a
little larger than the Q6A's model, and it is still small enough to answer in a
few seconds. Rockchip publishes no speed figures for it. Its nearest published
model, Qwen2.5 1.5B, makes 16.7 tokens a second on the RK3588
([benchmark](https://github.com/airockchip/rknn-llm/blob/release-v1.3.1/benchmark.md)).
Measured on the boxes, see [the two NPUs](#the-two-rockchip-npus).

Qwen3 normally "thinks" out loud before it answers. `GODWIT_LLM_TEMPLATE=qwen3`
makes `build_chat` write Qwen3's chat format with an empty thinking block,
which is how Qwen3 is told to answer straight away. The runtime's own chat
format is switched off so it is not applied twice. Stopping works as with
Genie: the service stops the model (`rkllm_abort`) at the first `}`, the end of
the JSON, at a request's `max_tokens`, or when a streaming client goes away.
The runtime is loaded with a limit of 512 new tokens and each request is held
to its own.

### Making the model file

RKLLM cannot load the model as Qwen publishes it. It needs a file converted by
`rkllm-toolkit` of the same version as the runtime (1.3.1). That file cannot
be downloaded, so [`rkllm/convert_model.py`](rkllm/convert_model.py) makes it
from Qwen's Hugging Face download, once for each chip:

| | RK3588 | RK3576 |
|---|---|---|
| Format | w8a8 (8-bit weights, 8-bit maths) | w4a16 (4-bit weights, 16-bit maths) |
| Method | normal | grq: slower to convert, more accurate at 4 bits |
| NPU cores used | 3 | 2 |
| File | `qwen3-1.7b-w8a8-rk3588.rkllm` (2.4 GB) | `qwen3-1.7b-w4a16-rk3576.rkllm` (1.5 GB) |
| Time to convert on a 20-core desktop with no GPU | About 25 minutes | About 24 hours (23 h 41 min) |

The step-by-step guide, from the download to the build, is in
[os/boards/recomputer-rk/README.md](../os/boards/recomputer-rk/README.md#how-a-model-file-is-made).
The build picks up the files from the folder that `GODWIT_RKLLM_MODEL_DIR`
names. Without it, the image builds without the language model.

### The two Rockchip NPUs

Neither NPU has memory of its own. The model sits in the box's main memory
(16 GB on both -40 boxes), so either model would fit on either box with room
to spare. Measured on the bench on 5 Dec 2026:

| | RK3588 | RK3576 |
|---|---|---|
| NPU cores used | 3 | 2 |
| Rated | 6 TOPS (INT8) | 6 TOPS (INT8) |
| Model format | w8a8 (8-bit weights) | w4a16 (4-bit weights) |
| Model file | 2.37 GB | 1.52 GB |
| Model loaded and ready after the service starts | 2.6-4.6 s | 2.8-2.9 s |
| First word of an answer | 0.25 s | 0.35 s |
| Writing speed | about 11 tokens/s | about 10 tokens/s |
| Command, examples already read | 0.5-1.4 s | 0.6-1.2 s |
| Command, examples read first | 3.7 s (4.7 s while the box is still starting) | 7.4-8.3 s |
| Memory: the service | not measured | 1.29 GB, of which 0.95 GB is the NPU's buffers |
| Memory: whole box at start, HMI running | 2.8 GB | 2.0 GB |

How the writing speed was measured: the same short question answered with
"OK", then with an answer long enough to reach the 96-token limit; the
difference in time over the difference in tokens. Both speeds are faster than
Piper speaks (about 3.5-4 tokens/s), so a spoken answer never waits for the
model once it has started.

**Why the formats differ.** Writing each token means reading every weight once,
so the speed depends on how fast memory delivers the weights more than on the
NPU's arithmetic. Rockchip's specifications give the RK3588 a 64-bit memory
bus and the RK3576 a 32-bit one (from the chip specifications, not measured
here). Halving the weights to 4 bits halves what the RK3576 reads per token,
which is how it keeps up with the RK3588. The cost is accuracy.

**Accuracy.** The 4-bit RK3576 is noticeably weaker at questions. Asked how
tall the Sears Tower is, the RK3588 answered correctly (1,451 feet, 442 m);
the RK3576 said 392 m and called it the tallest building in the world. Asked
"What is an Arduino?" directly, both answered correctly. A spoken try on the
RK3576 that seemed to fail was Whisper mishearing it as "What is an art we
know?".

An 8-bit model on the RK3576 should be more accurate, but would write at
roughly half the speed (an estimate, not measured), and every command the
patterns miss would wait about twice as long. Commands stay on the fastest
model a box has. If a more accurate model is added later, it is for
conversation only, with commands checked to be no slower. Whether RKLLM 1.3.1
converts w8a8 for the RK3576 is still to be checked.

### On the head unit

| Path | From |
|---|---|
| `/usr/libexec/godwit-llm/godwit_llm.py`, `godwit-llm.service` | `godwit-llm` recipe (`os/boards/recomputer-rk/meta-recomputer-rk/dynamic-layers/godwit/recipes-godwit/godwit-llm`) |
| `/usr/lib/librkllmrt.so` | `rkllm-runtime` |
| `/usr/share/godwit/llm/model.rkllm` | `godwit-llm-model`: the command model, converted for that chip |
| `/usr/share/godwit/llm/converse.rkllm` | `godwit-llm-model`: the question model, when the build has one (RK3588 by default) |
| `/usr/share/godwit/llm/models.env` | `godwit-llm-model`: the build's choice of models, read by `godwit-llm.service` |
| `/data/llm/models.env`, `/data/llm/*.rkllm` | Optional: a box's own models, without rebuilding. A factory reset erases them. |

The service runs as the user `godwit-llm` in the `render` group, because the
NPU appears as a graphics render device. To check the NPU by hand:

```sh
cat /sys/kernel/debug/rknpu/version /sys/kernel/debug/rknpu/load
curl -s 127.0.0.1:11434/
curl -s 127.0.0.1:11434/api/generate -d '{"prompt":"Say hi"}'
```

`GET /` answers `{"status": "ok", "backend": "npu", "runtime": "rkllm", ...}`
once the model is loaded.

Licences: Qwen3 is Apache-2.0. Rockchip's runtime comes in binary form under
the licence in the rknn-llm repository (BSD-3-Clause and MIT).

## Raspberry Pi (CPU, llama.cpp)

The Pi 5 and CM5 have no NPU, so `godwit-llm` runs the model on the CPU with
`GODWIT_LLM_BACKEND=llamacpp`. The `LlamaCpp` class starts `llama-server`
(llama.cpp) on the loopback (`127.0.0.1:11435`), waits for its `/health`, and
passes each request to its `/completion`, streamed. The HMI still talks to
`godwit_llm.py` on port 11434 and sees the same API as on the other boards.
llama.cpp keeps the start of the last prompt, so the command examples the HMI
sends first are read once; after a conversation they are read again
(about 1 s).

The model is unsloth's 4-bit `Qwen3-1.7B-Q4_0.gguf` (1.06 GB), the same Qwen3
1.7B the reComputers run. Measured on a Pi 5 (8 GB) with `llama-bench`, three
threads on cores 1 to 3:

| Quantization | Reading the prompt | Writing |
|---|---|---|
| Q4_0 (chosen) | 58 tokens/s | 9.0 tokens/s |
| Q4_K_M | 37 tokens/s | 8.6 tokens/s |

llama.cpp has to be built for the Cortex-A76 (`GGML_CPU_ARM_ARCH`): the image
is otherwise tuned for plain armv8-a, and without the A76's dot product
instructions prompt reading ran at 10 tokens/s.

On the Pi a command the patterns miss takes about 1 s in the model. A question
takes 2 to 3 s to read, then the answer is spoken a sentence at a time while
it is written, at about 6 tokens/s while the HMI's voice is also speaking.

| Path | From |
|---|---|
| `/usr/libexec/godwit-llm/godwit_llm.py`, `godwit-llm.service` | `godwit-llm` recipe (`os/boards/rpi-cm5/meta-rpi-cm5/dynamic-layers/godwit/recipes-godwit/godwit-llm`) |
| `/usr/bin/llama-server` and its libraries | `llama-cpp` recipe (`meta-rpi-cm5/recipes-ml/llama-cpp`), packages `llama-cpp-server` and `llama-cpp`; `llama-cpp-bench` is built but not in the image |
| `/usr/share/godwit/llm/model.gguf` | `godwit-llm-model` (`meta-rpi-cm5/recipes-ml/godwit-llm-model`), pinned by checksum |
| `/data/llm/models.env` | Optional: a box's own `LLAMA_MODEL` and other settings, without rebuilding. A factory reset erases it. |

The service runs as `godwit-llm`, held to cores 1 to 3 at low priority
(`CPUAffinity=1-3`, `Nice=10`), so the HMI keeps core 0. Its settings:

| Variable | Default |
|---|---|
| `LLAMA_MODEL` | `/usr/share/godwit/llm/model.gguf`. Empty turns the language model off. |
| `LLAMA_THREADS`, `LLAMA_THREADS_BATCH` | 3 and 3: threads for writing and for reading the prompt |
| `LLAMA_CONTEXT` | 2048 tokens |
| `LLAMA_PORT` | 11435, llama-server's own port on the loopback |

To check it by hand:

```sh
journalctl -u godwit-llm -b
python3 -c 'import urllib.request as u; print(u.urlopen("http://127.0.0.1:11434/").read().decode())'
```

`GET /` answers `{"status": "ok", "backend": "cpu", "runtime": "llamacpp", ...}`
once the model is loaded (about 5 s after boot). llama-server's log lines
`prompt eval time` and `eval time` give the speed of each request.

Licences: Qwen3 is Apache-2.0, llama.cpp is MIT.
