# sh Tools/build.sh : compile the editor target. Prints only errors and the result.
cd "$(dirname "$0")/.."; R="$(pwd -W)"; mkdir -p Saved/Dev
"${UE_ROOT:-/c/Program Files/Epic Games/UE_5.9}/Engine/Build/BatchFiles/Build.bat" SkywardEditor Win64 Development "-Project=$R/Skyward.uproject" -NoUBA -MaxParallelActions=6 -WaitMutex -NoHotReloadFromIDE "-Log=$R/Saved/Dev/Build.log" > Saved/Dev/build-out.txt 2>&1; X=$?
grep -E "error|Result:|Total execution" Saved/Dev/build-out.txt | sort -u | head -${1:-30} | cut -c1-260; exit $X
