#!/usr/bin/env bash
# Takes pictures of the town on a machine with no graphics card. Mesa's
# "lavapipe" does the drawing on the processor, so it is very slow.
# usage (as root, after in-engine.sh build): photos.sh <engine folder> <shader cache folder>
set -euo pipefail
root=$1 cache=$2
repo=$(cd "$(dirname "$0")/../.." && pwd)
apt-get update -qq
apt-get install -y -qq mesa-vulkan-drivers libvulkan1 vulkan-tools imagemagick >/dev/null
icd=$(ls /usr/share/vulkan/icd.d/lvp_icd*.json | head -1)
VK_ICD_FILENAMES=$icd vulkaninfo --summary | grep -E 'deviceName|apiVersion|driverInfo'

# Compiling shaders and drawing on the processor both need more memory than the runner has.
[ -f /more-swap ] || { fallocate -l 8G /more-swap; chmod 600 /more-swap; mkswap -q /more-swap; swapon /more-swap; }

# Runs outside the image, because its own Mesa is older, but at the same paths.
user=$(awk -F: '$1 == "ue4" { print $3 }' "$root/etc/passwd")
group=$(awk -F: '$1 == "ue4" { print $4 }' "$root/etc/passwd")
mkdir -p /home/ue4 /horizon "$cache" "$repo/Unreal/Saved/Photos"
mountpoint -q /home/ue4 || mount --bind "$root/home/ue4" /home/ue4
mountpoint -q /horizon || mount --bind "$repo" /horizon
chown -R "$user:$group" "$cache" "$repo/Unreal"

setpriv --reuid "$user" --regid "$group" --clear-groups env -i HOME=/home/ue4 USER=ue4 PATH=/usr/bin:/bin LANG=C.UTF-8 \
  VK_ICD_FILENAMES="$icd" "UE-LocalDataCachePath=$cache" \
  timeout 105m /home/ue4/UnrealEngine/Engine/Binaries/Linux/UnrealEditor /horizon/Unreal/HORIZON.uproject \
  -game -RenderOffscreen -vulkan -AllowCPUDevices -ResX=1280 -ResY=720 -ForceRes -UseFixedTimeStep -FPS=30 \
  -dpcvars=r.LumenScene.DirectLighting.UpdateFactor=1,r.LumenScene.Radiosity.UpdateFactor=1 \
  -unattended -nosound -nosplash -nothreadtimeout -stdout -FullStdOutLogOutput \
  -HorizonPhotos=/horizon/Unreal/Saved/Photos || echo "Unreal ended with code $?"
chmod -R a+rX "$cache"
du -sh "$cache"
ls -la "$repo/Unreal/Saved/Photos"
ls "$repo"/Unreal/Saved/Photos/*.png >/dev/null
# Also put small copies in the log, for readers who cannot download the artifact.
for picture in "$repo"/Unreal/Saved/Photos/*.png; do
  echo "PICTURE $(basename "$picture" .png)"
  convert "$picture" -quality 88 jpg:- | base64 -w 1000 | sed 's/^/PIC:/'
done
