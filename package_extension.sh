#!/bin/bash
set -euo pipefail

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
PKG_ROOT="$ROOT/dist"
EXT_ROOT="$PKG_ROOT/extensions/exact-sudoku"
DOC_ROOT="$PKG_ROOT/documents"
CONTAINER="${EXACT_SUDOKU_DOCKER_CONTAINER:-exact-sudoku-armhf-builder}"

rm -rf "$PKG_ROOT"
mkdir -p "$EXT_ROOT/bin/armhf" "$EXT_ROOT/lib/armhf" "$EXT_ROOT/LICENSES" "$DOC_ROOT"

cp "$ROOT/exact-sudoku" "$EXT_ROOT/bin/armhf/exact-sudoku"
cp "$ROOT/extension/config.xml" "$EXT_ROOT/config.xml"
cp "$ROOT/extension/menu.json" "$EXT_ROOT/menu.json"
cp "$ROOT/extension/launch_exact_sudoku.sh" "$EXT_ROOT/launch_exact_sudoku.sh"
cp "$ROOT/extension/stop_exact_sudoku.sh" "$EXT_ROOT/stop_exact_sudoku.sh"
cp "$ROOT/extension/tail_log_exact_sudoku.sh" "$EXT_ROOT/tail_log_exact_sudoku.sh"
cp "$ROOT/extension/shortcut_exact_sudoku.sh" "$DOC_ROOT/shortcut_exact_sudoku.sh"
cp "$ROOT/extension/NOTICE.txt" "$EXT_ROOT/NOTICE.txt"
cp "$ROOT/extension/README.md" "$EXT_ROOT/README-package.txt"
cp "$ROOT/licenses/"* "$EXT_ROOT/LICENSES/" 2>/dev/null || true

if docker exec "$CONTAINER" /bin/bash -lc 'test -f /src/exact-sudoku/exact-sudoku' >/dev/null 2>&1; then
    docker exec "$CONTAINER" /bin/bash -lc '
        {
            echo /lib/arm-linux-gnueabihf/ld-linux-armhf.so.3
            ldd /src/exact-sudoku/exact-sudoku | grep -oE "/[^[:space:]]+"
        } | sort -u
    ' > "$EXT_ROOT/LICENSES/RUNTIME-LIBS.txt"

    while IFS= read -r libpath; do
        [ -n "$libpath" ] || continue
        docker exec "$CONTAINER" /bin/bash -lc "cat '$libpath'" > "$EXT_ROOT/lib/armhf/$(basename "$libpath")"
    done < "$EXT_ROOT/LICENSES/RUNTIME-LIBS.txt"

    cat > "$EXT_ROOT/LICENSES/THIRD-PARTY-NOTICE.txt" <<EOF
This package bundles ARM shared libraries copied from the Docker build
container ($CONTAINER) to reduce Kindle-side external dependencies.

The exact bundled files are listed in RUNTIME-LIBS.txt. These libraries remain
under their own upstream licenses.
EOF
fi

chmod 755 "$EXT_ROOT/launch_exact_sudoku.sh" "$EXT_ROOT/stop_exact_sudoku.sh" "$EXT_ROOT/tail_log_exact_sudoku.sh" "$DOC_ROOT/shortcut_exact_sudoku.sh" "$EXT_ROOT/bin/armhf/exact-sudoku"
[ ! -f "$EXT_ROOT/lib/armhf/ld-linux-armhf.so.3" ] || chmod 755 "$EXT_ROOT/lib/armhf/ld-linux-armhf.so.3"

(
    cd "$PKG_ROOT"
    if command -v zip >/dev/null 2>&1; then
        zip -qr exact-sudoku-extension.zip extensions documents
    else
        python3 - <<'PY'
import os
import zipfile

with zipfile.ZipFile("exact-sudoku-extension.zip", "w", zipfile.ZIP_DEFLATED) as zf:
    for top in ("extensions", "documents"):
        for root, _, files in os.walk(top):
            for name in files:
                path = os.path.join(root, name)
                zi = zipfile.ZipInfo(path)
                zi.external_attr = (os.stat(path).st_mode & 0o777) << 16
                with open(path, "rb") as f:
                    zf.writestr(zi, f.read(), zipfile.ZIP_DEFLATED)
PY
    fi
)
echo "Package created:"
echo "  $PKG_ROOT/exact-sudoku-extension.zip"
echo
echo "Unzip this at /mnt/us so it creates:"
echo "  /mnt/us/extensions/exact-sudoku"
echo "  /mnt/us/documents/shortcut_exact_sudoku.sh"
