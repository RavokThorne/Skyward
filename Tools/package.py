"""python Tools/package.py NAME : package a Win64 Development build into Builds/NAME. Refuses to overwrite an existing build."""
import os, subprocess, sys, time
from pathlib import Path
R = Path(__file__).resolve().parents[1]; out = R / "Builds" / sys.argv[1]
if out.exists(): sys.exit(f"{out} already exists")
log = R / "Saved/Pack" / f"{sys.argv[1]}.txt"; log.parent.mkdir(parents=True, exist_ok=True); t = time.time()
uat = os.environ.get("UE_ROOT", r"C:\Program Files\Epic Games\UE_5.9") + r"\Engine\Build\BatchFiles\RunUAT.bat"
project = next(R.glob("*.uproject"))
line = f'""{uat}" BuildCookRun -project="{project}" -platform=Win64 -clientconfig=Development -noP4 -unattended -build -cook -stage -pak -iostore -archive -map=/Engine/Maps/Entry -archivedirectory="{out}""'
with log.open("w", encoding="utf-8", errors="replace") as f: code = subprocess.run("cmd /d /s /c " + line, stdout=f, stderr=subprocess.STDOUT).returncode
print("exit", code, f"{time.time()-t:.0f}s"); print("\n".join(x for x in log.read_text(encoding="utf-8", errors="replace").splitlines() if "Error:" in x or "BUILD " in x)[-1500:]); sys.exit(code)
