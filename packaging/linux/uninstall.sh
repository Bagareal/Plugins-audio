#!/bin/bash
# Removes the plug-ins of this package (asks which ones when there is a terminal). Same options as install.sh.
exec "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/install.sh" --uninstall "$@"
