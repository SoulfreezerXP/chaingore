import base64
import os
import sys
from pathlib import Path

template, wasm, output = map(Path, sys.argv[1:])
source = template.read_text(encoding="utf-8")
assets = template.parent.parent / "assets"
for placeholder, path in {
    "__WASM__": wasm,
    "__PLAYER_IDLE__": assets / "player-idle.png",
    "__PLAYER_WALK__": assets / "player-walk.png",
    "__ENVIRONMENT__": assets / "environment.png",
    "__CROWD__": assets / "crowd.png",
    "__EFFECTS__": assets / "effects.png",
    "__MUSIC__": assets / "CHAINSAW OVERDRIVE.mp3",
}.items():
    assert source.count(placeholder) == 1
    source = source.replace(placeholder, base64.b64encode(path.read_bytes()).decode("ascii"))
# A published build uses the monotonic workflow run number and retry number.
# Local playable builds use a counter stored only in their build directory.
run = os.environ.get("GITHUB_RUN_NUMBER", "")
attempt = os.environ.get("GITHUB_RUN_ATTEMPT", "1")
if run.isdecimal() and attempt.isdecimal():
    version = f"{run}.{attempt}"
else:
    counter = output.parent / ".build-number"
    number = int(counter.read_text(encoding="ascii")) + 1 if counter.exists() else 1
    counter.write_text(str(number), encoding="ascii")
    version = f"local-{number}"
assert source.count("__BUILD_VERSION__") == 1
source = source.replace("__BUILD_VERSION__", version)
output.write_text(source, encoding="utf-8")
print(f"Playable build {version}")
