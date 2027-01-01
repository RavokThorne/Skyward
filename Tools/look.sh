# SKY_MAT="Name Name" sh Tools/look.sh : rebuild only the named materials (empty = all). SKY_LOOK=tex,mat,kit picks the stages.
cd "$(dirname "$0")/.."; R="$(pwd -W)"; export SKY_LOOK="${SKY_LOOK:-mat}"; mkdir -p Saved/Dev
timeout 580 "${UE_ROOT:-/c/Program Files/Epic Games/UE_5.9}/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Skyward.uproject" -run=pythonscript "-script=$R/Tools/Look.py" -AllowCommandletRendering -unattended -nosplash "-abslog=$R/Saved/Dev/Look.txt" >/dev/null 2>&1; echo "look exit $?"
grep -E "SKY_LOOK (mat|kit|done)|Error:|error X" Saved/Dev/Look.txt | cut -c1-300 | tail -${1:-20}
