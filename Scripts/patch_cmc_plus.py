"""Apply Scaleborn's Unreal Engine 5.9 log-format fix to an installed CMC Plus copy."""
import argparse
from pathlib import Path
import re


PLUGIN = Path("Plugins/CMC_PLUS/Source/CMC_PLUS/NetworkPrediction/CMC_PredictorState.cpp")
LOG_LINE = re.compile(rb"(?m)^[^\r\n]*CanCombineWith: Unsupported variant type combination[^\r\n]*")
ARGUMENTS = re.compile(rb"(?<!\(int32\))\b(?:OldValue|NewValue)\.GetType\(\)")


def patch_log_format(path):
    original = path.read_bytes()
    matches = list(LOG_LINE.finditer(original))
    if len(matches) != 1:
        raise ValueError("This CMC Plus version does not contain the expected log message")
    match = matches[0]
    line = match.group()
    fixed = ARGUMENTS.sub(lambda argument: b"(int32)" + argument.group(), line)
    if any(b"(int32)" + value + b".GetType()" not in fixed for value in (b"OldValue", b"NewValue")):
        raise ValueError("The log arguments differ from the version used by Scaleborn")
    if fixed == line:
        return False
    path.write_bytes(original[:match.start()] + fixed + original[match.end():])
    return True


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path, nargs="?", default=Path(__file__).resolve().parents[1] / PLUGIN)
    path = parser.parse_args().file
    print("Applied the CMC Plus log-format fix." if patch_log_format(path) else "The CMC Plus log-format fix is already present.")
