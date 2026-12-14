#!/bin/sh
set -eu
cd "$(dirname "$0")"
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
if [ -f web/dist/index.html ] && command -v node >/dev/null && node -e 'process.exit(Number(process.versions.node.split(".")[0]) >= 20 ? 0 : 1)'; then
    exec node web/server/launch.mjs "$@"
fi
printf '%s\n' 'Opening the standalone installer. To build the full website, see README.md.'
open -a 'Google Chrome' 'PixelPom-Installer.html' || open -a 'Microsoft Edge' 'PixelPom-Installer.html' || open 'PixelPom-Installer.html'
