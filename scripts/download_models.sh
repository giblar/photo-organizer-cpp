#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
MODELS_DIR="${PROJECT_ROOT}/models/buffalo_l"
ZIP_PATH="${MODELS_DIR}/buffalo_l.zip"
URL="https://github.com/deepinsight/insightface/releases/download/v0.7/buffalo_l.zip"

mkdir -p "${MODELS_DIR}"

if [[ -f "${MODELS_DIR}/det_10g.onnx" && -f "${MODELS_DIR}/w600k_r50.onnx" ]]; then
    echo "Models already present in ${MODELS_DIR}"
    exit 0
fi

echo "Downloading InsightFace buffalo_l from ${URL}..."
curl -fL "${URL}" -o "${ZIP_PATH}"

echo "Extracting det_10g.onnx and w600k_r50.onnx..."
unzip -o -j "${ZIP_PATH}" "det_10g.onnx" "w600k_r50.onnx" -d "${MODELS_DIR}" || \
    unzip -o -j "${ZIP_PATH}" "buffalo_l/det_10g.onnx" "buffalo_l/w600k_r50.onnx" -d "${MODELS_DIR}"

rm -f "${ZIP_PATH}"

echo "Done. Installed:"
ls -lh "${MODELS_DIR}/det_10g.onnx" "${MODELS_DIR}/w600k_r50.onnx"
