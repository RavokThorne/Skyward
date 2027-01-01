# sh Tools/checks.sh EXE : every scripted check on the packaged build. Null-RHI checks run together, then the rendered ones.
cd "$(dirname "$0")/.."; ROOT="$(pwd -W)"; X="${1:?path to the packaged Skyward.exe}"; T="${2:-Checks}"; E="$ROOT/Saved/$T/Logs"; mkdir -p "$E"
run() { N=$1; shift; mkdir -p "Saved/$T/$N"; timeout 280 "$X" "$@" -unattended -nosplash -windowed -UseFixedTimeStep -FPS=60 "-userdir=$ROOT/Saved/$T/$N" "-abslog=$E/$N.txt" >/dev/null 2>&1; echo "$N exit $? pass $(grep -c 'SKY_.*PASS' "$E/$N.txt") fail $(grep -c 'SKY_.*FAIL\|SKY_BLOCKED\|SKY_GAP\|Fatal error\|Ensure condition' "$E/$N.txt") music lines $(grep -c SKY_MUSIC "$E/$N.txt")"; }
Q="-nullrhi -nosound -ResX=1600 -ResY=900"; V="-RenderOffscreen -ResX=1920 -ResY=1080"
run Test -SkyTest $Q & run Journey -SkyJourney $Q & run Menu -SkyMenu $Q & run Traverse -SkyTraverse $Q & run Ending -SkyJourney -SkyEnding $Q & run Trials -SkyTrials $Q & wait
run Display -SkyDisplay -nosound $V & run MenuView -SkyMenu -nosound $V & wait
run Music -SkyView $V & run Show -SkyShow -nosound $V & wait
run Tour -SkyTour -nosound -RenderOffscreen -ResX=2560 -ResY=1440
