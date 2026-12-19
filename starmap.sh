#!/usr/bin/env bash
set -e

FILE="starmap_2020_16k.exr"
URL="https://svs.gsfc.nasa.gov/vis/a000000/a004800/a004851/${FILE}"
OUT="starmap_16k.png"

echo "Downloading ${FILE} (~423 MB). It might take a short while..."
curl -L --progress-bar -o "${FILE}" "${URL}"

echo "Converting EXR (linear HDR) to PNG (sRGB)..."
ffmpeg -y -i "${FILE}" \
    -vf "zscale=t=linear:npl=100,format=gbrpf32le,tonemap=reinhard:desat=0,zscale=t=iec61966-2-1,format=rgb24" \
    "${OUT}"

echo "Done: ${OUT}"
rm starmap_2020_16k.exr
