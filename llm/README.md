# godwit-llm

The voice assistant's language model. When you say something the HMI's own
phrases do not cover, the HMI (`hmi/src/llm.*`) passes your words to this
service, and the model turns them into one of the HMI's commands, written as
JSON. Nothing leaves the head unit, and the model runs on the board's NPU (the
part of the chip built for AI), not on the processor's cores.

| Board | Model | NPU and runtime |
|---|---|---|
| Radxa Dragon Q6A | Llama 3.2 1B | Qualcomm Hexagon, through Qualcomm Genie |
| Seeed reComputer RK3588 and RK3576 | Qwen3 1.7B | Rockchip NPU, through Rockchip RKLLM (see [Rockchip NPU](#rockchip-npu-rkllm)) |

The Raspberry Pi boards have no NPU, so they run without a language model and
the HMI understands only its own phrases.

`godwit_llm.py` is adapted from TrailCurrent Peregrine's `genie_server.py` and
serves the same Ollama-style API on `127.0.0.1:11434`:

```
GET  /               {"status": "ok"} once the model is on the NPU (503 while it loads)
POST /api/generate   {"system": "...", "prompt": "..."}  ->  {"response": "...", "done": true}
POST /api/chat       {"messages": [{"role", "content"}], "prefill": "...", "stop": ["..."]}
                     ->  {"response": "...", "done": true}
```

It loads the NPU runtime once with ctypes (`libGenie.so` on the Q6A,
`librkllmrt.so` on the reComputers) and keeps the model in memory, so a
request costs only its own words. Standard library only.

The HMI uses `/api/chat`. A 1B model given rules alone rambles: it wraps the
JSON in explanations and runs to the token limit, about 10 s a request. Given
example turns whose answers are bare JSON, with its answer begun as
`{"action":"` and stopped at the first `}` (`GenieDialog_signal` aborts the
query), it answers in 1 to 3 s. The model itself still misreads some
requests, so the HMI checks every answer and its patterns take the common
phrasings first.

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
The real speed on each box is still to be measured.

Qwen3 normally "thinks" out loud before it answers. `GODWIT_LLM_TEMPLATE=qwen3`
makes `build_chat` write Qwen3's chat format with an empty thinking block,
which is how Qwen3 is told to answer straight away. The runtime's own chat
format is switched off so it is not applied twice. Stopping works as with
Genie: the service stops the model (`rkllm_abort`) at the first `}`, the end of
the JSON.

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
[os/boards/recomputer-rk/README.md](../os/boards/recomputer-rk/README.md#how-the-model-file-is-made).
The build picks up the files from the folder that `GODWIT_RKLLM_MODEL_DIR`
names. Without it, the image builds without the language model.

### On the head unit

| Path | From |
|---|---|
| `/usr/libexec/godwit-llm/godwit_llm.py`, `godwit-llm.service` | `godwit-llm` recipe (`os/boards/recomputer-rk/meta-recomputer-rk/dynamic-layers/godwit/recipes-godwit/godwit-llm`) |
| `/usr/lib/librkllmrt.so` | `rkllm-runtime` |
| `/usr/share/godwit/llm/model.rkllm` | `godwit-llm-model`, the converted file for that chip |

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
