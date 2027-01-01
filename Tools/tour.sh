# sh Tools/tour.sh NAME FLAGS... : run the uncooked game once with a private user directory. Prints check results.
cd "$(dirname "$0")/.."; R="$(pwd -W)"; N=$1; shift; mkdir -p "Saved/Dev/$N"
timeout 280 "${UE_ROOT:-/c/Program Files/Epic Games/UE_5.9}/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$R/Skyward.uproject" -game "$@" -unattended -nosplash -nosound -windowed -UseFixedTimeStep -FPS=60 "-userdir=$R/Saved/Dev/$N" "-abslog=$R/Saved/Dev/$N.txt" >/dev/null 2>&1
echo "$N exit $? pass $(grep -c 'SKY_.*PASS' Saved/Dev/$N.txt) fail $(grep -c 'SKY_.*FAIL\|SKY_BLOCKED\|Fatal error' Saved/Dev/$N.txt)"; grep -h 'SKY_.*FAIL\|SKY_BLOCKED\|Fatal error\|Ensure condition\|Failed to compile\|LogMaterial: Error' Saved/Dev/$N.txt | cut -c1-240 | head -12
