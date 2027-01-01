# sh Tools/bake.sh : rebuild the terrain static meshes from Scenery.cpp.
cd "$(dirname "$0")/.."; R="$(pwd -W)"; mkdir -p Saved/Dev
timeout 590 "${UE_ROOT:-/c/Program Files/Epic Games/UE_5.9}/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Skyward.uproject" -run=pythonscript "-script=$R/Tools/Bake.py" -unattended -nosplash "-abslog=$R/Saved/Dev/Bake.txt" >/dev/null 2>&1; echo "bake exit $?"
echo "pass $(grep -c 'SKY_BAKE PASS' Saved/Dev/Bake.txt)"; grep -E "SKY_BAKE (FAIL|saved)|Error:|Assert" Saved/Dev/Bake.txt | cut -c1-240 | head
