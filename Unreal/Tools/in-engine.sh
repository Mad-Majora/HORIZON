#!/usr/bin/env bash
# Builds or tests HORIZON inside an engine folder made by fetch-engine.sh.
# usage (as root): in-engine.sh <engine folder> build|materials|test
set -euo pipefail
root=$1 task=$2
repo=$(cd "$(dirname "$0")/../.." && pwd)

# Unreal refuses to run as root, so use the image's own user.
user=$(awk -F: '$1 == "ue4" { print $3 ":" $4 }' "$root/etc/passwd")
[ -n "$user" ] || { echo "no ue4 user in $root" >&2; exit 1; }
mkdir -p "$root/horizon" "$root/proc" "$root/dev"
mountpoint -q "$root/horizon" || mount --bind "$repo" "$root/horizon"
mountpoint -q "$root/proc" || mount -t proc proc "$root/proc"
mountpoint -q "$root/dev" || mount --rbind /dev "$root/dev"
chown -R "$user" "$repo/Unreal"
inside() { chroot --userspec="$user" "$root" /usr/bin/env -i HOME=/home/ue4 USER=ue4 PATH=/usr/local/bin:/usr/bin:/bin LANG=C.UTF-8 "$@"; }

engine=/home/ue4/UnrealEngine/Engine
project=/horizon/Unreal/HORIZON.uproject
case $task in
  build)
    inside "$engine/Build/BatchFiles/Linux/Build.sh" HORIZONEditor Linux Development -project="$project" -waitmutex ;;
  materials)
    # The materials are made by a script. Remake them only when that script changes.
    made=$repo/Unreal/Content/Horizon stamp=$(sha256sum "$repo/Unreal/Tools/make_materials.py" | cut -d' ' -f1)
    if [ "$(cat "$made/made-by.txt" 2>/dev/null)" = "$stamp" ]; then echo "materials are up to date"; exit 0; fi
    log=/tmp/materials.log
    inside timeout 20m "$engine/Binaries/Linux/UnrealEditor-Cmd" "$project" -run=pythonscript -script=/horizon/Unreal/Tools/make_materials.py -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities \
      -unattended -nullrhi -nosound -nosplash -stdout -FullStdOutLogOutput >"$log" 2>&1 || echo "Unreal ended with code $?"
    grep -q 'MATERIALS DONE' "$log" || { grep -E 'LogPython|Error|Fatal' "$log" | head -60; tail -40 "$log"; echo "the materials were not made" >&2; exit 1; }
    grep -E 'LogPython|LogMaterial|LogShader' "$log" | head -60 || true
    echo "$stamp" > "$made/made-by.txt"
    # Printed so that they can be committed. Compressed first to keep the log short.
    for f in "$made"/*; do echo "ASSET $(basename "$f")"; gzip -9c "$f" | base64 -w 1000 | sed 's/^/AST:/'; done ;;
  test)
    report=/horizon/Unreal/Saved/TestReport
    code=0
    inside timeout 40m "$engine/Binaries/Linux/UnrealEditor-Cmd" "$project" -unattended -nullrhi -nosound -nosplash -nopause -stdout -FullStdOutLogOutput \
      -ExecCmds="Automation RunTests Horizon;Quit" -ReportExportPath="$report" || code=$?
    # The exit code alone can say success when no test was found, so read the report.
    json=$root$report/index.json
    if [ ! -f "$json" ]; then
      echo "Unreal stopped before writing a test report (exit code $code)" >&2
      # A crash in one place is often caused by another that wrote where it should not. Look again with allocators that notice. The run fails either way.
      for how in "Horizon -doublefreefinder" "Horizon -purgatorymalloc" "Horizon.Player.Delves -stompmalloc"; do
        set -- $how; log=/tmp/again$2.log
        inside timeout 7m "$engine/Binaries/Linux/UnrealEditor-Cmd" "$project" -unattended -nullrhi -nosound -nosplash -nopause -stdout -FullStdOutLogOutput "$2" \
          -ExecCmds="Automation RunTests $1;Quit" >"$log" 2>&1 || echo "AGAIN $how: ended with code $?"
        grep -E "Test Completed|Malloc|malloc|Canary|canary" "$log" | head -20 | sed "s/^/AGAIN $2: /" || true
        grep -A45 -E "Critical error|Assertion failed|Ensure condition" "$log" | head -90 | sed "s/^/AGAIN $2: /" || true
      done
      exit 1
    fi
    sed -i '1s/^\xEF\xBB\xBF//' "$json"
    jq -r '.tests[] | "\(.state)  \(.fullTestPath)", (.entries[]?.event | "    \(.type): \(.message)")' "$json"
    jq -e '(.succeeded + .succeededWithWarnings) >= 1 and .failed == 0 and .notRun == 0' "$json" >/dev/null || { echo "tests did not pass" >&2; exit 1; } ;;
  *) echo "unknown task $task" >&2; exit 2 ;;
esac
