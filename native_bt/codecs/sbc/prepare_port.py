"""Generate the SBC frame decoder with our own sample reader (fast/sbc_fast.c); never modify SDK sources."""
import argparse
import hashlib
import json
from pathlib import Path


def generate(source, output):
    output.mkdir(parents=True, exist_ok=True)
    raw = (source/"decoder-sbc.c").read_bytes()
    text = raw.decode("utf-8")
    replacements = {
        "            OI_SBC_ReadSamplesJoint(context, &bs);": "            dbt_sbc_read_samples(context, &bs);",
        "            OI_SBC_ReadSamples(context, &bs);": "            dbt_sbc_read_samples(context, &bs);",
        '#include "oi_bitstream.h"': '#include "oi_bitstream.h"\nvoid dbt_sbc_read_samples(OI_CODEC_SBC_DECODER_CONTEXT *context, const OI_BITSTREAM *start);'}
    for before, after in replacements.items():
        if text.count(before) != 1:
            raise RuntimeError("Unexpected SBC source; review the port: " + before.strip())
        text = text.replace(before, after)
    data = text.encode("utf-8")
    if len(data) > 65536:
        raise RuntimeError("Unexpected generated SBC unit size")
    (output/"decoder-sbc.c").write_bytes(data)
    receipt = {"decoder-sbc.c": {"source_sha256": hashlib.sha256(raw).hexdigest(), "generated_sha256": hashlib.sha256(data).hexdigest()}}
    (output/"port.json").write_text(json.dumps(receipt, indent=2)+"\n")
    return receipt


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(generate(args.source, args.output), indent=2))
