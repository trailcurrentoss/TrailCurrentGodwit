#!/usr/bin/env python3
"""Convert the voice assistant's language model for the Rockchip NPU (RKLLM).

The Seeed reComputer RK3588 and RK3576 run Godwit's language model,
Qwen3 1.7B, through Rockchip's RKLLM runtime, which takes a model converted
by rkllm-toolkit. The toolkit and runtime versions must match: this is for
rkllm-toolkit 1.3.1, as rkllm-runtime_1.3.1.bb ships.

  python3 convert_model.py --model-dir Qwen3-1.7B --out-dir DIR [--platform rk3588 rk3576]
  python3 convert_model.py --model-dir Qwen3-4B --name qwen3-4b --out-dir DIR --platform rk3588

--model-dir is the Hugging Face checkpoint (config.json, tokenizer and
safetensors), from https://huggingface.co/Qwen/Qwen3-1.7B. Writes
DIR/<name>-<dtype>-<soc>.rkllm for each platform. The default name,
qwen3-1.7b, gives the files godwit-llm-model_1.0.bb looks for; --name makes a
file for another model (Qwen3 4B for answers on the RK3588, for example). Point the build at DIR with
GODWIT_RKLLM_MODEL_DIR in the build directory's conf/site.conf.

Setting up the toolkit (Python 3.10 to 3.12, x86-64 Linux, CPU only):

  python3.12 -m venv .venv && . .venv/bin/activate
  pip install torch==2.6.0 torchvision==0.21.0 --index-url https://download.pytorch.org/whl/cpu
  pip install -r requirements.txt        # from rknn-llm release-v1.3.1, rkllm-toolkit/packages
  pip install --no-deps rkllm_toolkit-1.3.1-cp312-cp312-linux_x86_64.whl

Each conversion uses every CPU core. On a 20-core desktop with no GPU, the
RK3588 file (w8a8) took about 25 minutes. The RK3576 file (w4a16 with grq,
which fine-tunes the quantized weights) took about 24 hours, using about
7 GB of memory; Rockchip recommends a CUDA GPU for grq. Run them one at a time
with --platform, the RK3588 first, under a memory cap such as
`systemd-run --user --scope -p MemoryMax=40G`.

The step-by-step guide is in os/boards/recomputer-rk/README.md.
"""

import argparse
import os
import sys

NAME = "qwen3-1.7b"
# Long enough for the HMI's instructions, examples and request (about 1000
# tokens) plus the answer
MAX_CONTEXT = 2048
# Per platform, as Rockchip's benchmark and export example recommend:
# NPU cores the model is split across, quantization, and its algorithm
# (normal for w8a8, grq for w4a16). The RK3576's NPU runs w4a16 much faster
# than w8a8.
PLATFORMS = {
    "rk3588": {"cores": 3, "dtype": "w8a8", "algorithm": "normal"},
    "rk3576": {"cores": 2, "dtype": "w4a16", "algorithm": "grq"},
}


def convert(model_dir, platform, out_path):
    from rkllm.api import RKLLM

    p = PLATFORMS[platform]
    llm = RKLLM()
    if llm.load_huggingface(model=model_dir, model_lora=None, device="cpu", dtype="float32",
                            custom_config=None, load_weight=True) != 0:
        sys.exit(f"{platform}: loading {model_dir} failed")
    # optimization_level 0, as Rockchip's benchmark figures were measured;
    # calibration with the toolkit's own data
    if llm.build(do_quantization=True, optimization_level=0, quantized_dtype=p["dtype"].upper(),
                 quantized_algorithm=p["algorithm"], target_platform=platform.upper(),
                 num_npu_core=p["cores"], extra_qparams=None, dataset=None,
                 hybrid_rate=0, max_context=MAX_CONTEXT) != 0:
        sys.exit(f"{platform}: building the model failed")
    if llm.export_rkllm(out_path) != 0:
        sys.exit(f"{platform}: exporting {out_path} failed")
    print(f"{platform}: wrote {out_path}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--model-dir", required=True, help="Hugging Face checkpoint (Qwen3 1.7B by default)")
    ap.add_argument("--name", default=NAME, help="start of the output file name (default: %(default)s)")
    ap.add_argument("--out-dir", required=True, help="where the .rkllm files go")
    ap.add_argument("--platform", nargs="+", choices=sorted(PLATFORMS), default=["rk3588", "rk3576"],
                    help="which boxes to convert for; the quick RK3588 one first by default")
    args = ap.parse_args()
    if not os.path.isfile(os.path.join(args.model_dir, "config.json")):
        sys.exit(f"{args.model_dir} has no config.json: not a Hugging Face checkpoint")
    os.makedirs(args.out_dir, exist_ok=True)
    for platform in args.platform:
        out = os.path.join(args.out_dir, f"{args.name}-{PLATFORMS[platform]['dtype']}-{platform}.rkllm")
        convert(args.model_dir, platform, out)


if __name__ == "__main__":
    main()
