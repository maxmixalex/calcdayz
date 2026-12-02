#!/usr/bin/env bash
# Download only the pinned Original reference directory, then compile artwork.
# The generated data is separate from the GPL code; see assets/NOTICE.md.
set -euo pipefail
reference=${1:?Usage: tools/prepare_assets.sh REFERENCE_CHECKOUT_DIRECTORY}
revision=40ac9cf58af806e2d7c1c0638f6c3214042239b7
if ! test -d "$reference/.git"; then
    git init "$reference"
    git -C "$reference" remote add origin https://github.com/NextDev65/MiniDayZ.git
    git -C "$reference" sparse-checkout init --cone
    git -C "$reference" sparse-checkout set original_docs
    git -C "$reference" fetch --depth 1 --filter=blob:none origin "$revision"
    git -C "$reference" checkout --detach FETCH_HEAD
fi
test "$(git -C "$reference" rev-parse HEAD)" = "$revision"
python3 tools/assets.py compile "$reference/original_docs"
python3 tools/assets.py verify assets/calcdayz.cdza
