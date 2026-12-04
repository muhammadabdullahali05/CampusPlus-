#!/usr/bin/env sh
# One-time setup on macOS/Linux: Git repository, Python packages, tests, then opens VS Code.
cd "$(dirname "$0")"
[ -d .git ] || { git init -b main && git add -A && git commit -m "CCMS: initial import"; }
python3 -m pip install -r requirements.txt --quiet
python3 -m pytest -q
command -v code >/dev/null && code .
echo "Done. Run ./run.sh and open http://127.0.0.1:5000"
