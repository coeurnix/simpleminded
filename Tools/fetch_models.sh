#!/bin/sh
# Dev helper: fetch the Tryll speech models into TryllStorage/models (<owner>--<repo>/<file>) with resumable curl.
# The game downloads these itself on first run; this is only for slow or flaky networks.
cd "$(dirname "$0")/../TryllStorage/models" || exit 1

dl() {
  repo=$1; f=$2; size=$3; dir=$(echo "$repo" | sed 's#/#--#')
  out="$dir/$f"; mkdir -p "$(dirname "$out")"
  if [ -f "$out" ] && [ "$(stat -c %s "$out")" = "$size" ]; then echo "have $out"; return; fi
  for i in $(seq 1 300); do
    s=0; [ -f "$out.part" ] && s=$(stat -c %s "$out.part")
    [ "$s" -ge "$size" ] && break
    curl -sL -C - --speed-limit 20000 --speed-time 30 -o "$out.part" "https://huggingface.co/$repo/resolve/main/$f"
    sleep 2
  done
  if [ "$(stat -c %s "$out.part")" = "$size" ]; then mv "$out.part" "$out"; echo "done $out"; else echo "FAILED $out"; fi
}

P=csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8
dl $P tokens.txt 93939
dl $P decoder.int8.onnx 11845274
dl $P joiner.int8.onnx 6355277

T=csukuangfj2/sherpa-onnx-pocket-tts-int8-2026-01-26
for e in $(curl -s "https://huggingface.co/api/models/$T/tree/main?recursive=true" | python -c "import json,sys; [print(f['path']+':'+str(f['size'])) for f in json.load(sys.stdin) if f['type']=='file' and not f['path'].endswith(('.md','.gitattributes'))]" | tr -d '\r'); do
  dl $T "${e%%:*}" "${e##*:}"
done

dl $P encoder.int8.onnx 652282294
echo ALL_DONE
