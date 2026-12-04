#!/usr/bin/env sh
# Campus Complaint Management System - macOS / Linux launcher
cd "$(dirname "$0")"
python3 -m pip install -r requirements.txt --quiet
python3 app.py "$@"
