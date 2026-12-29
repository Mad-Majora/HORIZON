#!/usr/bin/env bash
# Builds or tests HORIZON inside an engine folder made by fetch-engine.sh.
# usage (as root): in-engine.sh <engine folder> build|test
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
  test)
    report=/horizon/Unreal/Saved/TestReport
    code=0
    inside timeout 40m "$engine/Binaries/Linux/UnrealEditor-Cmd" "$project" -unattended -nullrhi -nosound -nosplash -nopause -stdout -FullStdOutLogOutput \
      -ExecCmds="Automation RunTests Horizon;Quit" -ReportExportPath="$report" || code=$?
    # The exit code alone can say success when no test was found, so read the report.
    json=$root$report/index.json
    [ -f "$json" ] || { echo "Unreal stopped before writing a test report (exit code $code)" >&2; exit 1; }
    sed -i '1s/^\xEF\xBB\xBF//' "$json"
    jq -r '.tests[] | "\(.state)  \(.fullTestPath)", (.entries[]?.event | "    \(.type): \(.message)")' "$json"
    jq -e '(.succeeded + .succeededWithWarnings) >= 1 and .failed == 0 and .notRun == 0' "$json" >/dev/null || { echo "tests did not pass" >&2; exit 1; } ;;
  *) echo "unknown task $task" >&2; exit 2 ;;
esac
