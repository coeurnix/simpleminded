"""Transcribe retakes with the same local Parakeet model used for in-game input."""
import sys
import subprocess
from pathlib import Path
import numpy as np
import sherpa_onnx

model = next(Path("TryllStorage/models").glob("*parakeet*/**/encoder.int8.onnx")).parent
recognizer = sherpa_onnx.OfflineRecognizer.from_transducer(
    **{part: str(model / f"{part}.int8.onnx") for part in ("encoder", "decoder", "joiner")},
    tokens=str(model / "tokens.txt"), num_threads=4, feature_dim=128, model_type="nemo_transducer")
for folder in sys.argv[1:]:
    for path in sorted(Path(folder).glob("*.wav")):
        pcm = subprocess.check_output(["ffmpeg", "-loglevel", "error", "-i", str(path), "-ac", "1",
                                       "-ar", "16000", "-f", "f32le", "-"])
        stream = recognizer.create_stream()
        stream.accept_waveform(16000, np.frombuffer(pcm, np.float32))
        recognizer.decode_stream(stream)
        print(path.stem, stream.result.text, flush=True)
